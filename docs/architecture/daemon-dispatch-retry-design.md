---
type: doc
status: done
area: project
tags: [daemon,dispatch,retry,design]
---

# Design: Retry with Exponential Backoff — Daemon Task-Dispatch Layer

**Historical** — Design for the Multica daemon repo, not for this one — parked here from a shared session. Dated record (2026-08-21); it reads as what was found then, not as guidance now.
**Issue:** PSP-128 (Phase 1)
**Label:** discipline:architecture
**Scope:** Multica daemon task-dispatch layer (the component that invokes agents over the socket/API)
**Companion issues:** PSP-129 (fallback routing), PSP-130 (failure metrics)
**Status:** Design complete. Implementation target is the Multica daemon repo, **not** PSPalatro (this repo contains no daemon dispatch code — see "Where this lives" below).

---

## 1. Where this lives

The code that invokes agents and observed the 8 consecutive Vision-agent socket failures is the **Multica daemon task-dispatch layer**, i.e. the platform runtime that:

1. receives a task/run to execute,
2. dispatches it to an agent by opening a socket / sending an API request,
3. waits for completion.

That layer is part of the Multica platform, **not** the PSPalatro game sources (`src/`, `Balatro V0.11/`). A grep of the PSPalatro working tree for `dispatch | daemon | socket | retry | backoff` returns nothing — confirming the dispatch layer is out of this repo's tree. This document is therefore an architecture design to be handed to the platform/daemon team for implementation. No PSPalatro source is modified (respecting the "out of scope" rule and the golden rule to never touch `Balatro V0.11/` or `src/main.c`).

---

## 2. Problem statement

Today the dispatch call is a single attempt:

```
result = invoke_agent(task)   // may throw transient SocketError
```

A transient socket error (connection reset, ECONNRESET, ETIMEDOUT, ECONNREFUSED during a blip, TLS handshake hiccup, 5xx/502/503/504 from the gateway) immediately becomes a permanent run failure. The Vision agent failed 8/8 runs purely on socket errors — none were real capability failures.

## 3. Goals / Acceptance

- Transient socket errors are retried automatically with **exponential backoff + jitter**.
- A single transient error never produces a permanent failure.
- A **max-attempts cap** prevents infinite loops.
- Retries are **only** applied to classified-transient errors; permanent errors fail fast.
- Each attempt, backoff wait, and final outcome is emitted as a metric (hooks PSP-130) and, on exhaustion, falls through to fallback routing (hooks PSP-129).

## 4. Error classification (transient vs permanent)

Only retry what is genuinely recoverable. Maintain an explicit allow-list of transient conditions; everything else is permanent.

| Class | Examples | Retry? |
|-------|----------|--------|
| Transient socket | `ECONNRESET`, `ETIMEDOUT`, `ECONNREFUSED` (during blip), `EHOSTUNREACH`, TLS handshake timeout, read/write timeout | ✅ |
| Transient HTTP | 502, 503, 504, 429 (rate limit, when `Retry-After` honored) | ✅ |
| Transient HTTP | 500 (only if safe/idempotent call) | ✅ (configurable) |
| Permanent | 400, 401, 403, 404, agent-not-found, payload-validation errors, auth/scope errors | ❌ |
| Permanent | explicit `non_retryable` sentinel raised by the transport | ❌ |

Implementation note: the classifier receives the exception type **and** (when applicable) the HTTP status. Unknown/unmapped errors are treated as **permanent** by default (fail closed — never blindly loop on an unclassified error).

## 5. Backoff algorithm

Exponential backoff with full jitter, capped:

```
attempt   = 0
base      = BACKOFF_BASE_MS       // e.g. 250 ms
cap       = BACKOFF_MAX_MS        // e.g. 30_000 ms
factor    = 2
max_tries = MAX_ATTEMPTS          // e.g. 8

while attempt < max_tries:
    attempt += 1
    try:
        return invoke_agent(task)
    except TransientError as e:
        if attempt >= max_tries:
            raise RetryExhausted(e)        // -> fallback routing (PSP-129)
        exp   = min(cap, base * factor ** (attempt - 1))
        sleep = random_uniform(0, exp)     // full jitter
        metrics.emit("dispatch_retry",
                     attempt=attempt, wait_ms=sleep, reason=classify(e))
        sleep(sleep)
// loop exit is guarded by attempt >= max_tries, so no infinite loop
```

Key properties:
- **Full jitter** (`random(0, exp)`) avoids thundering-herd synchronization across many concurrent dispatchers.
- **Cap** bounds worst-case latency (here 30 s between the last two attempts).
- **`factor ** (attempt-1)`** gives 250 ms, 500, 1 s, 2 s, 4, 8, 16, 30(capped) — 8 attempts ≈ 61 s total worst case, well within a run's tolerance.
- The `while attempt < max_tries` guard is the single source of truth for the loop bound.

### Configuration (env / daemon config)

```
DISPATCH_RETRY_MAX_ATTEMPTS=8
DISPATCH_BACKOFF_BASE_MS=250
DISPATCH_BACKOFF_MAX_MS=30000
DISPATCH_BACKOFF_JITTER=full        # full | equal | none
DISPATCH_RETRY_ON_5XX=true
```

## 6. Idempotency & safety

- The **dispatch layer must only retry when `invoke_agent` is idempotent or the task is still in a pre-commit/delivered-unacked state.** If a call timed out *after* the agent started, a blind retry can double-execute. The transport must expose a `delivered`/`acked` signal:
  - If the socket failed **before** delivery was confirmed → safe to retry.
  - If delivery was confirmed but the response was lost → do **not** retry the agent; treat as in-flight and reconcile (or hand to fallback). 
- If the daemon cannot determine delivery state, retry is permitted only for connection-level failures (no bytes sent / no ACK), never for "sent, awaiting response" timeouts unless the agent contract is idempotent.

## 7. Observability (PSP-130 hooks)

Emit a metric per attempt and per outcome:

- `dispatch_attempt{agent,reason}` — count of each attempt.
- `dispatch_retry_wait_ms` — histogram of backoff sleeps.
- `dispatch_outcome{agent,result=success|retry_exhausted|permanent}` — final disposition.
- `dispatch_total_retries` — counter of retries that eventually succeeded (proves the mechanism recovers transient failures).

These feed the PSP-130 failure-metrics dashboard so the 8/8 Vision pattern becomes visible as "recovered by retry" rather than "8 silent failures."

## 8. Fallback routing (PSP-129 hooks)

When `RetryExhausted` is raised after `max_attempts`, the dispatcher must **not** drop the task silently. It should:

1. mark the run as `retry_exhausted` (not `failed`),
2. invoke the PSP-129 fallback path (re-route to an alternate agent / queue / human),
3. record the original transient error for diagnostics.

This keeps the "no permanent failure on a transient error" guarantee end-to-end: even if one dispatcher's retries are exhausted, the task is rerouted rather than lost.

## 9. Pseudocode — wrapper (drop-in around `invoke_agent`)

```python
@dataclass
class RetryConfig:
    max_attempts: int = 8
    base_ms: int = 250
    max_ms: int = 30_000
    factor: float = 2.0
    retry_on_5xx: bool = True

def classify(err, status=None) -> ErrorClass:
    if isinstance(err, (ConnReset, Timeout, ConnRefused, HostUnreach, TLSHandshakeTimeout)):
        return TRANSIENT
    if status in (502, 503, 504):
        return TRANSIENT
    if status == 429:
        return TRANSIENT  # honor Retry-After upstream
    if status == 500 and cfg.retry_on_5xx:
        return TRANSIENT
    return PERMANENT  # default fail-closed

def dispatch_with_retry(task, cfg: RetryConfig = RetryConfig()):
    last = None
    for attempt in range(1, cfg.max_attempts + 1):
        try:
            return invoke_agent(task)          # only retry if not yet delivered
        except Exception as e:
            last = e
            if classify(e) is PERMANENT:
                raise                          # fast fail
            if attempt == cfg.max_attempts:
                break
            exp = min(cfg.max_ms, cfg.base_ms * cfg.factor ** (attempt - 1))
            wait = random.uniform(0, exp)
            metrics.emit("dispatch_retry", attempt=attempt, wait_ms=wait)
            time.sleep(wait / 1000.0)
    raise RetryExhausted(last)                 # -> PSP-129 fallback
```

## 10. Testing plan (for the daemon repo)

- **Unit:** classifier returns `TRANSIENT` for 502/503/504/timeout/connreset, `PERMANENT` for 400/401/403/404 and unknown.
- **Unit:** backoff sequence within `[0, cap]` and never exceeds `max_attempts` iterations.
- **Sim:** inject `ConnReset` on attempts 1..k-1, success on k → assert success returned, `k-1` retries emitted.
- **Sim:** inject `ConnReset` on all attempts → assert `RetryExhausted` raised exactly once after `max_attempts`, and fallback hook invoked.
- **Sim:** inject `400` → assert immediate `PERMANENT` raise, zero retries.

## 11. Deliverable summary

- This design satisfies PSP-128 acceptance: exponential backoff + jitter, transient-only retry, max-attempts cap (no infinite loop), no permanent failure on transient (fallback hook).
- **Implementation is deferred to the Multica daemon repo**, because the dispatch layer does not live in PSPalatro. No PSPalatro game source is changed.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
