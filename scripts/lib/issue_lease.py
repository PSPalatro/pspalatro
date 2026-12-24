#!/usr/bin/env python3
"""Git-ref issue leases — atomic arbitration via refs/heads/claims/issue-N (#1454).

Two concurrent push attempts to the same ref: only one succeeds (Git's native
fast-forward-only push is the compare-and-swap).  This replaces the label-only
pre-flight check, which permitted check-then-act races.

Usage:
    issue-lease claim   <issue> <session> [--ttl SECS] [--remote NAME]
    issue-lease renew   <issue> <session> [--remote NAME]
    issue-lease release <issue> <session> [--remote NAME]
    issue-lease status  <issue>            [--remote NAME]

Exit codes: 0 = success, 1 = claimed by another / lease expired / not owner,
            2 = local/git error — including a lease ref that could not be *read*,
                which is reported as an error and never as "unclaimed" (#2119).
"""
from __future__ import annotations

import json
import os
import re
import subprocess
import sys
import time
from calendar import timegm
from dataclasses import dataclass
from pathlib import Path

# #1990: the claim path asks whether the fix is already on the mainline, so the
# queue stops handing out solved work. Imported here rather than duplicated —
# two answers to "has this landed" is how the last two gates drifted apart.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from bounded_run import StepTimeout, step_timeout  # noqa: E402
from bounded_run import run as bounded_run  # noqa: E402
from fix_reachability import Verdict, reachability  # noqa: E402

# ── constants ──────────────────────────────────────────────────────────────
REF_PREFIX = "refs/heads/claims/issue-"
DEFAULT_TTL_SECS = 6 * 3600  # 6 hours
EXIT_OK = 0
EXIT_NOT_OWNED = 1
EXIT_ERROR = 2
# #1990: distinct from EXIT_NOT_OWNED on purpose. "Someone else holds the lease"
# is a *retry later* answer; "this is already solved" is a *do not start* answer,
# and an agent burning its dispatch on the wrong one is the bug being fixed.
EXIT_ALREADY_LANDED = 3


def _flag_off(name: str) -> bool:
    """True when an operator has deliberately disabled a gate via `NAME=0`.

    Read from the environment rather than a CLI flag so it survives the several
    entry points that call claim (dispatch.py, session-start.sh, a human at a
    terminal) without each needing to know about it.
    """
    return os.environ.get(name, "").strip() in ("0", "off", "false", "no")


class LeaseReadError(Exception):
    """The lease ref could not be read from the remote (transport or local failure).

    Distinct from "no lease exists": a lease that cannot be read must not be
    treated as free (#2119).  Every caller fails closed on this.
    """


def _report_read_failure(issue: int, remote: str, err: object) -> None:
    """Name a failed lease read for the operator, and say what it was *not*.

    The word "unclaimed" is deliberately absent: this line is the alternative
    to it, and a reader (or a grep) must be able to tell them apart.
    """
    print(f"ERROR: cannot read lease for issue #{issue} from remote '{remote}': {err}",
          file=sys.stderr)
    print(f"  fail-closed: the lease was not arbitrated — do not treat issue #{issue} as free",
          file=sys.stderr)


# ── helpers ────────────────────────────────────────────────────────────────
def _git(*args: str, cwd: str | None = None, check: bool = True,
         input: str | None = None) -> subprocess.CompletedProcess:
    """Run git under a wall-clock cap, with stdin dead and prompts disabled (#2639).

    This used to be `subprocess.run(...)` with neither bound. A `git push` whose
    transport never answered, or one that decided to ask for a password, waited
    for as long as it liked — against the throwaway remote as readily as against
    GitHub. Now the narrowest layer in the chain reports first and names the
    command: `StepTimeout` carries `git ls-remote …`, not just "the check hung".

    `--no-optional-locks` keeps git from taking the index lock for opportunistic
    background work: a lease read is a read, and a claim may run while another
    session is doing something in the same checkout.
    """
    return bounded_run(
        ["git", "--no-optional-locks"] + list(args),
        cwd=cwd, check=check, input=input,
    )


def _git_ok(*args: str, cwd: str | None = None, **kwargs) -> subprocess.CompletedProcess:
    return _git(*args, cwd=cwd, check=True, **kwargs)


def _stderr(result: subprocess.CompletedProcess | subprocess.CalledProcessError) -> str:
    """git's own words for a non-zero push ('' when it exited 0)."""
    if result.returncode == 0:
        return ""
    return ((result.stderr or result.stdout) or "").strip()


class UnknownRemoteError(Exception):
    """A remote was named explicitly but this repository has no such remote.

    Falling back to another remote here would read and push against a host the
    caller did not ask for — the same class of fail-open as reading `github`
    regardless of `--remote` (#2119).  Every caller fails closed on this.
    """


def _resolve_remote(repo: str, name: str | None) -> str:
    """Return the remote name to push claims to.

    A `name` the caller passed explicitly is honoured or rejected — never
    silently replaced.  The `github` → `origin` walk applies only when the
    caller named nothing, where a best-effort choice is the whole point.
    """
    if name:
        try:
            url = _git_ok("remote", "get-url", name, cwd=repo).stdout.strip()
        except subprocess.CalledProcessError as e:
            raise UnknownRemoteError(
                f"git remote get-url {name}: {_stderr(e) or f'git exited {e.returncode}'}"
            ) from e
        if url:
            return name
        raise UnknownRemoteError(f"remote '{name}' has no URL configured")
    for candidate in ("github", "origin"):
        try:
            url = _git_ok("remote", "get-url", candidate, cwd=repo).stdout.strip()
            if url:
                return candidate
        except subprocess.CalledProcessError:
            continue
    return "origin"


def _ref(issue: int) -> str:
    return f"{REF_PREFIX}{issue}"


def _remote_ref(issue: int) -> str:
    return f"{_ref(issue)}:heads/{_ref(issue)}"


def _tree(repo: str) -> str:
    """The empty tree — what a lease commit is built on (#1624).

    A lease commit's tree is only a container for its message; nothing reads it
    (the payload lives in the message, and `_parse_payload` is the only reader).
    Building it on HEAD's tree made the *push* carry that tree: a parentless commit
    gives the client no commit boundary against which HEAD's tree is provably
    common, so a fresh claim shipped ~1056 objects / 13.6 MiB (measured) instead of
    a few bytes, and the remote answered `error: RPC failed; HTTP 400 …` on every
    attempt from a checkout without `http.postBuffer` raised — the fault #1624 is
    about.  The empty tree makes the same push 167 bytes, so no client setting can
    turn it back into a large POST.

    `--stdin` is fed an *empty* input on purpose: without `input`, the child
    inherits this process's stdin and `hash-object` blocks until EOF (measured: a
    20 s timeout under a reader that keeps the pipe open) — which would hang a
    claim run on a terminal.
    """
    return _git_ok("hash-object", "-t", "tree", "--stdin", cwd=repo, input="").stdout.strip()


def _commit_message(payload: dict) -> str:
    return f"issue-lease {json.dumps(payload, separators=(',', ':'))}"


def _parse_payload(msg: str) -> dict | None:
    """Extract the lease payload from a commit message."""
    prefix = "issue-lease "
    if msg.startswith(prefix):
        try:
            return json.loads(msg[len(prefix):])
        except json.JSONDecodeError:
            return None
    return None


def _now_iso() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


def _remote_lease(repo: str, issue: int, remote: str) -> tuple[str | None, dict | None]:
    """Read the lease ref on `remote`: returns (tip_sha, payload), (None, None) if absent.

    Both halves come from one `ls-remote`, so the sha and the payload always describe
    the same state of the ref — which is what lets a caller compare *the ref* with the
    commit it built instead of trusting a push exit code (#1615).

    Raises `LeaseReadError` when the ref cannot be read at all (transport failure,
    bad remote name, or the lease commit not present in the local object store).
    A read failure is NOT the same as "no lease exists" — callers must fail closed.
    """
    try:
        line = _git_ok("ls-remote", "--heads", remote, _ref(issue), cwd=repo).stdout.strip()
        if not line:
            return None, None
        sha = line.split()[0]
        msg = _git_ok("log", "-1", "--format=%s", sha, cwd=repo).stdout.strip()
        return sha, _parse_payload(msg)
    except subprocess.CalledProcessError as e:
        raise LeaseReadError(_stderr(e) or f"git exited {e.returncode}") from e


def _remote_tip_sha(repo: str, issue: int, remote: str) -> str | None:
    """Return the commit SHA at the tip of claims/issue-N on the remote, or None."""
    return _remote_lease(repo, issue, remote)[0]


def _read_head(repo: str, issue: int, remote: str) -> dict | None:
    """Read the lease payload from the tip of claims/issue-N on `remote`, or None.

    Raises `LeaseReadError` when the ref cannot be read — a transport failure is
    not "no lease" (#2119).  Every caller must fail closed on that.
    """
    return _remote_lease(repo, issue, remote)[1]


@dataclass(frozen=True)
class PushResult:
    """The outcome of one claim-ref push attempt.

    `won` is decided by the *ref's state*, never by the push exit code alone.  The
    observed transport fault (`error: RPC failed; HTTP 400 …`) sometimes exits
    non-zero *after* the ref has landed, so the exit code reports a loss that did
    not happen — and the recovery it invites (releasing a lease you hold) hands the
    issue to the next worker mid-flight (#1615).
    """

    won: bool
    previous_owner: str  # session_id at the ref before the push ('' if none/unknown)
    remote_owner: str  # session_id at the ref after the attempt ('' if absent/unknown)
    remote_sha: str  # the ref's tip after the attempt ('' if absent)
    push_rc: int  # git push's exit code (the last attempt's, when retried)
    push_error: str  # git's own stderr when it exited non-zero ('' otherwise)
    attempts: int = 1  # push attempts used; >1 means the retry caught a transport fault (#1624)
    first_error: str = ""  # the first attempt's stderr, kept when a retry then won
    read_error: str = ""  # the ref could not be READ back — the verdict is unknown (#2119)

    @property
    def state_unknown(self) -> bool:
        """True when the ref's state could not be read, so `won` decided nothing."""
        return bool(self.read_error)


def _push_claim(repo: str, issue: int, commit_sha: str, remote: str) -> PushResult:
    """Push commit_sha to claims/issue-N and report what the *ref* says afterwards.

    The transport fault is intermittent (#1615, #1624), so an attempt that leaves the
    ref *absent* is retried once: that is the only shape a second push of the same
    refspec can fix.  A ref that exists and carries someone else's commit is a
    genuine compare-and-swap loss — the CAS did its job — and is never retried.

    A read failure is *not* folded into "the ref is absent" (#2119): that would
    report a loss the ref's state never proved, and the recovery it invites
    (releasing a lease you hold) is the fault #1615 was about.  It is carried on
    `read_error` and the caller fails closed on `state_unknown`.
    """
    ref = _ref(issue)
    read_error = ""

    # Snapshot remote before push
    try:
        _, before = _remote_lease(repo, issue, remote)
    except LeaseReadError as e:
        # The pre-push snapshot is advisory (it only names the previous owner in a
        # failure message), so it degrades to "unknown" rather than aborting.
        before, read_error = None, str(e)
    previous_owner = (before or {}).get("session_id", "")

    # Push (fast-forward only)
    # #2594: a claim ref is bookkeeping, not source. The code pre-push lane
    # judges source pushes; invoking it here let a dirty checkout refuse the
    # lease and report the hook's failure as "could not push claim ref".
    result = _git("push", "--no-verify", remote, f"{commit_sha}:{ref}",
                  cwd=repo, check=False)

    # The ref's state is the verdict.  Read it back on *every* push, not only the
    # successful ones: a non-zero exit that still landed our commit is a win, and a
    # zero exit that did not is not.
    remote_sha, after = None, None
    try:
        remote_sha, after = _remote_lease(repo, issue, remote)
    except LeaseReadError as e:
        read_error = str(e)
    first_error = _stderr(result)
    attempts = 1

    while attempts < 2 and not remote_sha and not read_error:
        result = _git("push", "--no-verify", remote, f"{commit_sha}:{ref}",
                      cwd=repo, check=False)
        attempts += 1
        try:
            remote_sha, after = _remote_lease(repo, issue, remote)
        except LeaseReadError as e:
            read_error = str(e)

    won = bool(remote_sha) and remote_sha == commit_sha

    return PushResult(
        won=won,
        previous_owner=previous_owner,
        remote_owner=(after or {}).get("session_id", ""),
        remote_sha=remote_sha or "",
        push_rc=result.returncode,
        push_error=_stderr(result),
        attempts=attempts,
        first_error=first_error if won and attempts > 1 else "",
        read_error=read_error,
    )


def _report_push_error(push: PushResult) -> None:
    """Echo git's own words for a non-zero push — hiding them cost a session a diagnosis.

    `FAIL: could not push claim ref` on its own does not say *why*; the line git
    printed (`RPC failed; HTTP 400 …`) is the one that names the condition (#1615).
    """
    if not push.push_error:
        return
    for i, line in enumerate(push.push_error.splitlines()):
        prefix = f"  git push exited {push.push_rc}: " if i == 0 else "  "
        print(prefix + line)


def _repo_slug(repo: str) -> str | None:
    """`owner/name` for this checkout's canonical remote, or None.

    #2104: the label lives on the GitHub issue, so dropping it needs a repo
    slug for `gh issue edit`. Resolved by URL rather than by remote NAME: this
    repo's `origin` is a local backup mirror with no issues at all, and
    naming it would silently address the wrong repository (the same trap
    issue-lease.sh hit in #1559).
    """
    for cand in ("github", "origin"):
        url = _git("remote", "get-url", cand, cwd=repo, check=False).stdout.strip()
        if not url:
            continue
        m = re.search(r"github\.com[:/]+([^/]+)/([^/\s]+?)(?:\.git)?$", url)
        if m:
            return f"{m.group(1)}/{m.group(2)}"
    return None


def _drop_in_progress_label(repo: str, issue: int) -> str | None:
    """Remove `in-progress` from an issue. Returns a note on failure, else None.

    #2104: the label was applied on claim and never removed, so 205 issues
    carried it and none were open. Best-effort by design — the lease ref is
    the CAS primitive and it is already released by the time this runs. A gh
    failure here is bookkeeping debt, not a failed release, so it is reported
    and never turned into a non-zero exit.
    """
    if _flag_off("LEASE_LABEL"):
        return None
    slug = _repo_slug(repo)
    if not slug:
        return "no github remote found — label not cleared"
    try:
        r = bounded_run(
            ["gh", "issue", "edit", str(issue), "--repo", slug,
             "--remove-label", "in-progress"],
            cwd=repo,
        )
    except StepTimeout as e:
        # Best-effort by design (the lease ref is already released); say which
        # step ran out of time rather than hanging a release on it (#2639).
        return str(e)
    if r.returncode != 0:
        return (r.stderr or r.stdout or "gh issue edit failed").strip().splitlines()[-1]
    return None


def _is_expired(lease: dict) -> bool:
    expires = lease.get("expires_at")
    if not expires:
        return False
    try:
        exp = timegm(time.strptime(expires, "%Y-%m-%dT%H:%M:%SZ"))
        return time.time() > exp
    except (ValueError, OverflowError):
        return False


# ── actions ────────────────────────────────────────────────────────────────
def cmd_claim(repo: str, issue: int, session: str, ttl: int, remote: str | None) -> int:
    remote_name = remote or "github"
    try:
        existing = _read_head(repo, issue, remote_name)
    except LeaseReadError as e:
        _report_read_failure(issue, remote_name, e)
        return EXIT_ERROR
    if existing and not _is_expired(existing):
        owner = existing.get("session_id", "unknown")
        print(f"FAIL: issue #{issue} claimed by {owner} (lease expires {existing.get('expires_at', '?')})")
        return EXIT_NOT_OWNED

    # #1990: before handing out a lease, ask whether the work is already done.
    # The lease answers "is anyone working this" and never "is this already
    # done", so the queue handed out solved work — six seeded issues in a row
    # reached an agent whose fix was already on github/main (#1912 was the
    # open one; the other four were closed near-misses).
    #
    # FAIL OPEN. Only a proven LANDED refuses. Anything we could not establish
    # returns UNKNOWN and the lease is still granted, because refusing on an
    # unreadable input blocks real work behind an invisible verification failure
    # (#2002's lesson). The flag exists so an operator can see the check and
    # override it deliberately.
    if not _flag_off("LEASE_REACHABILITY"):
        try:
            verdict = reachability(repo, issue)
        except Exception as exc:  # never let the gate break the dispatch path
            print(f"WARN: reachability check for #{issue} raised {type(exc).__name__}: {exc} "
                  "— claiming anyway (fail open)")
            verdict = Verdict("UNKNOWN", "the check raised")
        if verdict.landed:
            print(f"FAIL: issue #{issue} looks SOLVED already — {verdict.detail}")
            print(f"      Nothing to implement. Close it citing that evidence, or if the")
            print(f"      issue is still genuinely open, claim it with LEASE_REACHABILITY=0")
            print(f"      and say why the cited fix is not the answer.")
            return EXIT_ALREADY_LANDED
        if verdict.status == "UNKNOWN":
            # Loud, because this is the case that silently disables the gate.
            print(f"NOTE: could not tell whether #{issue} is already fixed ({verdict.detail}) "
                  "— claiming anyway (fail open)")

    now = _now_iso()
    expires = time.strftime("%Y-%m-%dT%H:%M:%SZ",
                            time.gmtime(time.time() + ttl))
    payload = {"session_id": session, "claimed_at": now, "expires_at": expires}
    msg = _commit_message(payload)

    # Build the commit, parented on the old lease (if any) so push is fast-forward.
    # The tree is the empty tree: the message is the payload, and HEAD's tree would
    # ride the push (13.6 MiB, HTTP 400) — see `_tree` (#1624).
    tree = _tree(repo)
    try:
        parent = _remote_tip_sha(repo, issue, remote_name)
    except LeaseReadError as e:
        # The parent is what makes the push fast-forward, so this one is fatal:
        # without it we would build a parentless commit and push over the ref.
        _report_read_failure(issue, remote_name, e)
        return EXIT_ERROR
    cmd = ["commit-tree", tree]
    if parent:
        cmd += ["-p", parent]
    commit_sha = _git_ok(*cmd, cwd=repo, input=msg).stdout.strip()

    # Check expiry BEFORE doing any work
    try:
        existing = _read_head(repo, issue, remote_name)
    except LeaseReadError as e:
        _report_read_failure(issue, remote_name, e)
        return EXIT_ERROR
    lease_active = existing and not _is_expired(existing)

    # Push the claim — atomic compare-and-swap via fast-forward-only
    push = _push_claim(repo, issue, commit_sha, remote_name)
    if push.state_unknown:
        # The push may well have landed; we could not read the ref to find out.
        # Reporting FAIL would be a verdict the ref's state never gave, and the
        # usual response to it — release and move on — hands a held issue away.
        _report_read_failure(issue, remote_name, push.read_error)
        return EXIT_ERROR
    if not push.won:
        # The ref's tip is the verdict; name whoever actually holds it, which is
        # not necessarily who held it before our push (#1615).
        contender = push.remote_owner or push.previous_owner
        if contender and contender != session:
            print(f"FAIL: issue #{issue} claimed by {contender} (another session won the race)")
        else:
            print(f"FAIL: could not push claim ref for issue #{issue}")
        _report_push_error(push)
        return EXIT_NOT_OWNED
    # Only reject overwrite if the lease was still active when we started
    if lease_active and push.previous_owner and push.previous_owner != session:
        print(f"FAIL: issue #{issue} was claimed by {push.previous_owner} — overwritten (lease conflict)")
        return EXIT_NOT_OWNED
    if push.push_rc != 0:
        # The push reported failure but the ref carries our commit: the claim stands.
        # Say so loudly rather than swallowing a transport fault (#1615).
        print(f"WARN: git push exited {push.push_rc} for issue #{issue}, "
              "but the claim ref landed at our commit — the claim stands")
        _report_push_error(push)

    if push.attempts > 1 and push.won:
        # A retry that hides its cause loses the diagnosability #1615 asked for, so
        # say that it took two attempts and show what the first one reported (#1624).
        print(f"NOTE: the claim push left the ref unset and succeeded on attempt "
              f"{push.attempts} (#1624)")
        for i, line in enumerate(push.first_error.splitlines()):
            if i >= 2:
                break
            print(f"  git push exited {push.push_rc}: {line}" if i == 0 else f"  {line}")

    print(f"OK: issue #{issue} claimed by {session} (expires {expires})")
    return EXIT_OK


def cmd_renew(repo: str, issue: int, session: str, remote: str | None) -> int:
    remote_name = remote or "github"
    try:
        existing = _read_head(repo, issue, remote_name)
    except LeaseReadError as e:
        _report_read_failure(issue, remote_name, e)
        return EXIT_ERROR
    if not existing:
        print(f"FAIL: issue #{issue} has no active lease to renew")
        return EXIT_NOT_OWNED
    if existing.get("session_id") != session:
        print(f"FAIL: issue #{issue} claimed by {existing.get('session_id', '?')} — not yours")
        return EXIT_NOT_OWNED
    if _is_expired(existing):
        print(f"FAIL: issue #{issue} lease already expired ({existing.get('expires_at', '?')}) — claim again")
        return EXIT_NOT_OWNED

    now = _now_iso()
    expires = time.strftime("%Y-%m-%dT%H:%M:%SZ",
                            time.gmtime(time.time() + DEFAULT_TTL_SECS))
    payload = {"session_id": session, "claimed_at": now, "expires_at": expires}
    msg = _commit_message(payload)

    tree = _tree(repo)  # the empty tree — see `cmd_claim`/`_tree` (#1624)
    try:
        parent = _remote_tip_sha(repo, issue, remote_name)
    except LeaseReadError as e:
        _report_read_failure(issue, remote_name, e)
        return EXIT_ERROR
    cmd = ["commit-tree", tree]
    if parent:
        cmd += ["-p", parent]
    commit_sha = _git_ok(*cmd, cwd=repo, input=msg).stdout.strip()

    push = _push_claim(repo, issue, commit_sha, remote_name)
    if push.state_unknown:
        _report_read_failure(issue, remote_name, push.read_error)
        return EXIT_ERROR
    if not push.won:
        print(f"FAIL: could not renew claim for issue #{issue}")
        _report_push_error(push)
        return EXIT_NOT_OWNED
    if push.push_rc != 0:
        print(f"WARN: git push exited {push.push_rc} for issue #{issue}, "
              "but the claim ref landed at our commit — the renewal stands")
        _report_push_error(push)

    print(f"OK: issue #{issue} lease renewed by {session} (expires {expires})")
    return EXIT_OK


def cmd_release(repo: str, issue: int, session: str, remote: str | None) -> int:
    remote_name = remote or "github"
    try:
        existing = _read_head(repo, issue, remote_name)
    except LeaseReadError as e:
        _report_read_failure(issue, remote_name, e)
        return EXIT_ERROR
    if not existing:
        print(f"FAIL: issue #{issue} has no active lease")
        return EXIT_NOT_OWNED
    if existing.get("session_id") != session:
        print(f"FAIL: issue #{issue} claimed by {existing.get('session_id', '?')} — not yours")
        return EXIT_NOT_OWNED

    # Delete the claim ref by pushing an empty refspec
    result = _git("push", "--no-verify", remote_name, f":{_ref(issue)}", cwd=repo, check=False)
    if result.returncode != 0:
        print(f"FAIL: could not release claim for issue #{issue}")
        return EXIT_NOT_OWNED

    # Clean up local tracking branch if it exists
    try:
        _git_ok("update-ref", "-d", _ref(issue), cwd=repo)
    except subprocess.CalledProcessError:
        pass

    print(f"OK: issue #{issue} released by {session}")

    # #2104: drop the label too. The label was the pre-lease claim signal and
    # nothing removed it on release, so it accumulated on 205 closed issues and
    # the pre-flight gate began hard-blocking re-verification of closed work.
    # Releasing the ref without clearing the label leaves exactly that debt, so
    # the CAS primitive now owns the whole lifecycle rather than half of it.
    note = _drop_in_progress_label(repo, issue)
    if note:
        print(f"WARN: released #{issue}, but its 'in-progress' label is still on "
              f"GitHub ({note}) — pre-flight-claim-check.sh will keep reporting "
              f"it as claimed until it is removed")
    return EXIT_OK


def cmd_status(repo: str, issue: int, remote: str | None) -> int:
    remote_name = remote or "github"
    try:
        existing = _read_head(repo, issue, remote_name)
    except LeaseReadError as e:
        _report_read_failure(issue, remote_name, e)
        return EXIT_ERROR
    if not existing:
        print(f"issue #{issue}: unclaimed")
        return EXIT_OK

    owner = existing.get("session_id", "unknown")
    expires = existing.get("expires_at", "unknown")
    claimed_at = existing.get("claimed_at", "unknown")
    if _is_expired(existing):
        print(f"issue #{issue}: expired (claimed by {owner}, expired {expires})")
    else:
        print(f"issue #{issue}: claimed by {owner} (since {claimed_at}, expires {expires})")
    return EXIT_OK


# ── CLI entry ──────────────────────────────────────────────────────────────
USAGE = """\
Usage: issue-lease <command> <issue> [session] [options]

Commands:
    claim   <issue> <session>   Claim an issue (atomic; fails if another session wins)
    renew   <issue> <session>   Renew an existing lease (must be the owner)
    release <issue> <session>   Release a claimed issue (must be the owner)
    status  <issue>             Show claim status for an issue

Options:
    --ttl SECS    Lease duration in seconds (default: 21600 = 6h, claim only)
    --remote NAME Git remote name (default: github, then origin)

Exit codes:
    0   success
    1   claimed by another / not owner / lease expired
    2   local/git error — including a lease ref that could not be read, which is
        reported as an error and never as "unclaimed" (fail-closed, #2119)
"""


def _resolve_for_cli(repo: str, name: str | None) -> str | None:
    """Resolve the remote for the CLI, or print the failure and return None.

    An unknown `--remote` is the same fail-open as an unreadable ref: falling
    back to another host would read and push against a remote the caller did
    not name, so it exits 2 with git's own words (#2119).
    """
    try:
        return _resolve_remote(repo, name)
    except UnknownRemoteError as e:
        print(f"ERROR: {name!r}: {e}", file=sys.stderr)
        print(f"  fail-closed: no lease was arbitrated — pass a remote this repository has",
              file=sys.stderr)
        return None
    except StepTimeout as e:
        print(f"ERROR: could not resolve the remote: {e}", file=sys.stderr)
        print("  fail-closed: no lease was arbitrated", file=sys.stderr)
        return None


def main() -> int:
    args = sys.argv[1:]
    if not args or args[0] in ("-h", "--help", "help"):
        print(USAGE)
        return EXIT_OK

    command = args[0]
    if command not in ("claim", "renew", "release", "status"):
        print(f"Unknown command: {command}", file=sys.stderr)
        print(USAGE, file=sys.stderr)
        return EXIT_ERROR

    # Find the repo root
    try:
        repo = _git_ok("rev-parse", "--show-toplevel").stdout.strip()
    except subprocess.CalledProcessError:
        print("ERROR: not inside a git repository", file=sys.stderr)
        return EXIT_ERROR
    except StepTimeout as e:
        # Even locating the checkout is a bounded step now; a timeout here is the
        # same answer as an unreadable repository (#2639).
        print(f"ERROR: could not audit: {e}", file=sys.stderr)
        print(f"  step: {e.step}", file=sys.stderr)
        return EXIT_ERROR

    # Parse remaining args
    positional = []
    ttl = DEFAULT_TTL_SECS
    remote = None
    i = 1
    while i < len(args):
        if args[i] == "--ttl" and i + 1 < len(args):
            ttl = int(args[i + 1]); i += 2
        elif args[i] == "--remote" and i + 1 < len(args):
            remote = args[i + 1]; i += 2
        else:
            positional.append(args[i]); i += 1

    if command == "status":
        if len(positional) < 1:
            print("ERROR: status requires <issue>", file=sys.stderr)
            return EXIT_ERROR
        issue = int(positional[0])
        r = _resolve_for_cli(repo, remote)
        if r is None:
            return EXIT_ERROR
        return _named_step_guard(issue, lambda: cmd_status(repo, issue, r))

    if len(positional) < 2:
        print(f"ERROR: {command} requires <issue> and <session>", file=sys.stderr)
        return EXIT_ERROR

    issue = int(positional[0])
    session = positional[1]
    r = _resolve_for_cli(repo, remote)
    if r is None:
        return EXIT_ERROR

    if command == "claim":
        return _named_step_guard(issue, lambda: cmd_claim(repo, issue, session, ttl, r))
    elif command == "renew":
        return _named_step_guard(issue, lambda: cmd_renew(repo, issue, session, r))
    elif command == "release":
        return _named_step_guard(issue, lambda: cmd_release(repo, issue, session, r))

    return EXIT_ERROR  # unreachable


def _named_step_guard(issue: int, action) -> int:
    """Turn an unbounded step into a could-not-audit that names it (#2639).

    Exit 2, never 0 and never 1: the lease was not arbitrated, so "someone else
    holds it" would be a verdict the ref never gave, and "you have it" would be
    worse. A hang is now the same class of answer as an unreadable ref — the read
    failed, and the failure says which command failed.
    """
    try:
        return action()
    except StepTimeout as e:
        print(f"ERROR: could not audit issue #{issue}: {e}", file=sys.stderr)
        print(f"  step: {e.step}", file=sys.stderr)
        print(f"  stdio is not interactive and the cap is {step_timeout():g}s "
              f"(ISSUE_LEASE_STEP_TIMEOUT) — the lease was NOT arbitrated, so this "
              f"is exit 2, not a verdict about the ref", file=sys.stderr)
        return EXIT_ERROR


if __name__ == "__main__":
    raise SystemExit(main())
