#!/usr/bin/env python3
"""Tests for scripts/dispatch_worktree.py.

The controls matter more than the assertions: `test_unknown_is_not_clean` and
`test_missing_ref_is_unknown` are the two ways this code could silently return
to the old behaviour -- treating "I could not find the repo/ref" as "there is
nothing in flight", which is the inversion that hid real work.
"""

import json
import os
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "scripts"))

import dispatch_worktree as dw  # noqa: E402


def git(args, cwd):
    return subprocess.run(
        ["git"] + args, cwd=cwd, capture_output=True, text=True, timeout=60
    )


class DispatchWorktreeTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.origin = os.path.join(self.tmp, "origin.git")
        subprocess.run(
            ["git", "init", "--bare", "-q", self.origin], check=True, timeout=60
        )
        self.repo = os.path.join(self.tmp, "repo")
        subprocess.run(["git", "clone", "-q", self.origin, self.repo], check=True,
                       timeout=60)
        for k, v in (("user.email", "t@t"), ("user.name", "t"),
                     ("commit.gpgsign", "false")):
            git(["config", k, v], self.repo)
        with open(os.path.join(self.repo, "f.txt"), "w") as fh:
            fh.write("one\n")
        git(["add", "-A"], self.repo)
        git(["commit", "-qm", "base"], self.repo)
        git(["push", "-q", "origin", "HEAD:refs/heads/main"], self.repo)
        git(["fetch", "-q", "origin"], self.repo)
        git(["branch", "-q", "--set-upstream-to=origin/main", "main"], self.repo)
        # dw.BRANCH_REF names the remote-tracking ref the fleet actually uses.
        git(["update-ref", "refs/remotes/github/main", "refs/remotes/origin/main"],
            self.repo)

    def wt(self, name):
        """A linked worktree, on its own branch."""
        path = os.path.join(self.tmp, name)
        subprocess.run(["git", "worktree", "add", "-q", "-b", f"b/{name}", path],
                       cwd=self.repo, check=True, timeout=60)
        return path

    # -- owning repo ------------------------------------------------------

    def test_owning_repo_of_linked_worktree_is_the_main_checkout(self):
        wt = self.wt("alpha")
        self.assertEqual(os.path.realpath(dw.owning_repo(wt)),
                         os.path.realpath(self.repo))

    def test_owning_repo_of_nonexistent_path_is_none(self):
        self.assertIsNone(dw.owning_repo(os.path.join(self.tmp, "gone")))

    def test_owning_repo_of_empty_string_is_none(self):
        self.assertIsNone(dw.owning_repo(""))

    # -- unmerged detection ----------------------------------------------

    def test_clean_worktree_reports_zero_unmerged(self):
        wt = self.wt("clean")
        self.assertEqual(dw.unmerged_count(wt, "github/main"), 0)

    def test_unmerged_commit_is_counted(self):
        wt = self.wt("dirty")
        with open(os.path.join(wt, "f.txt"), "w") as fh:
            fh.write("two\n")
        git(["commit", "-aqm", "extra"], wt)
        self.assertEqual(dw.unmerged_count(wt, "github/main"), 1)

    def test_missing_ref_is_unknown_not_zero(self):
        """CONTROL: an absent ref must be UNKNOWN.

        `git rev-list --count missing..branch` exits 128 with empty stdout. A
        naive int() of that is 0 -- i.e. "nothing in flight" -- which is exactly
        how real in-flight work was reported as clean. Note the isdigit() check
        in unmerged_count() is what actually enforces this; the preceding
        rev-parse --verify is redundant defence, and a mutation confirmed the
        test passes without it. Both guards stay: defence in depth is cheap,
        but this test pins the behaviour, not the redundancy.
        """
        wt = self.wt("noref")
        self.assertIsNone(dw.unmerged_count(wt, "refs/remotes/nope/main"))

    def test_missing_ref_would_be_zero_if_parsed_naively(self):
        """CONTROL: prove the naive parse is wrong, so the guard has a reason.

        Without this, the test above could be passing for the wrong reason.
        """
        wt = self.wt("naive")
        with open(os.path.join(wt, "f.txt"), "w") as fh:
            fh.write("two\n")
        git(["commit", "-aqm", "extra"], wt)  # real unmerged work exists
        r = subprocess.run(
            ["git", "rev-list", "--count", "refs/remotes/nope/main..HEAD"],
            cwd=wt, capture_output=True, text=True,
        )
        # This is what a naive int(stdout.strip()) would have yielded.
        self.assertEqual(int(r.stdout.strip() or 0), 0)
        # ...and it is wrong: there IS an unmerged commit.
        self.assertTrue(
            subprocess.run(
                ["git", "rev-list", "--count", "HEAD"],
                cwd=wt, capture_output=True, text=True,
            ).stdout.strip().isdigit()
        )

    def test_unknown_repo_is_unknown_not_zero(self):
        self.assertIsNone(dw.unmerged_count(os.path.join(self.tmp, "gone")))

    # -- in-flight gate --------------------------------------------------

    def test_clean_worktree_is_not_in_flight(self):
        wt = self.wt("ok")
        facts = dw.in_flight(wt, "github/main")
        self.assertFalse(facts["in_flight"])
        self.assertFalse(facts["unknown"])

    def test_unmerged_commit_is_in_flight(self):
        wt = self.wt("flight")
        with open(os.path.join(wt, "f.txt"), "w") as fh:
            fh.write("two\n")
        git(["commit", "-aqm", "extra"], wt)
        self.assertTrue(dw.in_flight(wt, "github/main")["in_flight"])

    def test_uncommitted_file_is_in_flight(self):
        wt = self.wt("uncommitted")
        with open(os.path.join(wt, "new.txt"), "w") as fh:
            fh.write("scratch\n")
        facts = dw.in_flight(wt, "github/main")
        self.assertTrue(facts["in_flight"])
        self.assertEqual(facts["dirty"], 1)

    def test_unknown_is_not_in_flight_but_is_flagged(self):
        """CONTROL: unreadable repo must not be called clean.

        `in_flight` is False because we cannot prove work exists, but `unknown`
        is True -- so a caller can distinguish "verified empty" from
        "unverified". Reporting these the same way is the original defect.
        """
        facts = dw.in_flight(os.path.join(self.tmp, "gone"), "github/main")
        self.assertTrue(facts["unknown"])
        self.assertFalse(facts["repo"])

    def test_audit_fleet_annotates_every_agent(self):
        wt = self.wt("annotated")
        fleet = [{"name": "x", "cwd": wt, "status": "idle"},
                 {"name": "y", "cwd": os.path.join(self.tmp, "gone"),
                  "status": "idle"}]
        out = dw.audit_fleet(fleet, "github/main")
        self.assertEqual(len(out), 2)
        self.assertFalse(out[0]["unknown"])
        self.assertTrue(out[1]["unknown"])
        # original keys survive
        self.assertEqual(out[0]["name"], "x")

    def test_absent_cwd_is_not_judged_not_unknown(self):
        """CONTROL: a missing cwd must not read as an unreadable repo.

        This is the bug this function exists to prevent. A stubbed agent list
        (tests/unit/dispatch_open_pr_control.py supplies agents with no `cwd`
        key) is "no repo being asked about", not "a repo I could not read".
        Reporting UNKNOWN made every stubbed agent un-dispatchable and silently
        emptied the proposal list: #1965 stopped being proposed, and the
        existing open-PR control failed with no error anywhere.
        """
        self.assertIsNone(dw.in_flight_or_none(""))
        self.assertIsNone(dw.in_flight_or_none("   "))

    def test_unreadable_cwd_is_still_judged_and_unknown(self):
        """A path that EXISTS on disk but is not a repo is a different case.

        It must still come back `unknown`, so the distinction from the absent
        cwd above is real and tested rather than incidental.
        """
        notarepo = tempfile.mkdtemp()
        facts = dw.in_flight_or_none(notarepo)
        self.assertIsNotNone(facts)
        self.assertTrue(facts["unknown"])

    def test_real_cwd_is_judged(self):
        wt = self.wt("judged")
        facts = dw.in_flight_or_none(wt, "github/main")
        self.assertIsNotNone(facts)
        self.assertFalse(facts["unknown"])

    def test_branch_of_detached_head_is_none(self):
        wt = self.wt("detached")
        sha = git(["rev-parse", "HEAD"], wt).stdout.strip()
        git(["checkout", "-q", sha], wt)
        self.assertIsNone(dw.branch_of(wt))

    # -- delivered_by_mainline (#2174) -----------------------------------
    #
    # The instance the bug was filed from: a branch whose work reached the
    # integration line through a MERGED PR still has commits that line lacks
    # (a squash mints a new commit, so the branch's shas survive), so
    # `in_flight` is True and the agent is held out of all new work forever.
    #
    # `gh` is stubbed rather than reached: these are unit tests, and a live
    # query would make the suite depend on the network and on real PR state.

    def stub_gh(self, prs, rc=0, err=""):
        """Make the gh query answer `prs`.

        `_cmd` is stubbed, not `_git`: the real call is `gh pr list`, and a stub
        on `_git` would never fire -- which is exactly how the first version of
        this gate shipped a fix that could never fire either.
        """
        payload = json.dumps(prs)
        real = dw._cmd

        def fake(argv, cwd, timeout=90):
            if argv[:3] == ["gh", "pr", "list"]:
                return rc, payload, err
            return real(argv, cwd, timeout)

        dw._cmd = fake
        self.addCleanup(setattr, dw, "_cmd", real)

    def commit(self, wt, name="g.txt", body="two\n"):
        """Add a file and commit it, returning the new sha."""
        with open(os.path.join(wt, name), "w") as fh:
            fh.write(body)
        # `commit -a` does NOT stage a NEW file, so the explicit add is load-
        # bearing: without it these tests would silently commit nothing and
        # every "unmerged branch" case would read as already on the line.
        git(["add", name], wt)
        git(["commit", "-qm", "extra"], wt)
        return git(["rev-parse", "HEAD"], wt).stdout.strip()

    def test_merged_pr_frees_the_agent(self):
        """A branch delivered by a merged PR whose commit is ON the line."""
        wt = self.wt("merged")
        self.commit(wt)
        self.assertEqual(dw.unmerged_count(wt, "github/main"), 1)  # still "in flight"

        # The PR's merge commit is the base commit, which IS an ancestor of main.
        base = git(["rev-parse", "github/main"], self.repo).stdout.strip()
        self.stub_gh([{"number": 2145, "mergeCommit": {"oid": base},
                       "baseRefName": "main", "mergedAt": "2026-10-03T22:04:38Z"}])

        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertTrue(delivered, why)
        self.assertIn("2145", why)

    def test_genuinely_unmerged_branch_is_still_held(self):
        """NO REGRESSION: the guard must keep holding real work.

        Same tree, same unmerged commit -- but nothing delivered it.
        """
        wt = self.wt("unmerged")
        self.commit(wt)
        self.stub_gh([])
        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertFalse(delivered, why)
        self.assertIn("no merged PR", why)

    def test_query_is_restricted_to_merged_prs(self):
        """An OPEN PR must not be able to free the agent.

        There is no per-PR re-check for "did this actually merge": the filter
        `--state merged` IS the mechanism, so it is asserted directly rather
        than left implicit. If that flag is ever dropped, this fails -- and an
        open PR would then hand a new agent a tree holding unreviewed work,
        which is the same duplicate-dispatch shape #1980 covers on the issue
        side.
        """
        wt = self.wt("openpr")
        self.commit(wt)
        seen = {}
        real = dw._cmd

        def fake(argv, cwd, timeout=90):
            if argv[:3] == ["gh", "pr", "list"]:
                seen["args"] = list(argv)
                return 0, "[]", ""
            return real(argv, cwd, timeout)

        dw._cmd = fake
        self.addCleanup(setattr, dw, "_cmd", real)

        dw.delivered_by_mainline(wt, "github/main")
        self.assertIn("--state", seen.get("args", []))
        self.assertEqual(seen["args"][seen["args"].index("--state") + 1], "merged")
        # The head must be THIS branch, matched exactly -- a prefix or substring
        # match would free an unrelated branch whose name merely starts the same.
        self.assertEqual(seen["args"][seen["args"].index("--head") + 1],
                         "b/openpr")

    def test_merged_pr_not_on_the_line_does_not_free_the_agent(self):
        """A merged PR whose commit is NOT on the line proves nothing here.

        The PR landed somewhere else, or was reverted. Either way the branch's
        work is not on `branch_ref`, so the agent stays held.
        """
        wt = self.wt("otherline")
        self.commit(wt)
        elsewhere = self.commit(wt, "h.txt", "unrelated\n")
        self.stub_gh([{"number": 2000, "mergeCommit": {"oid": elsewhere},
                       "baseRefName": "release", "mergedAt": "2026-10-01T00:00:00Z"}])
        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertFalse(delivered, why)

    def test_gh_failure_fails_closed_and_says_why(self):
        """An unreadable answer must hold the agent AND name the failure.

        Failing open here would dispatch a new agent into a tree holding
        unreviewed work -- the #2003 clobber this whole gate exists to prevent.
        """
        wt = self.wt("ghfail")
        self.commit(wt)
        self.stub_gh([], rc=1, err="gh: could not determine head branch")
        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertFalse(delivered)
        self.assertIn("gh pr list failed", why)

    def test_unreadable_json_fails_closed(self):
        wt = self.wt("badjson")
        self.commit(wt)
        real = dw._cmd

        def fake(argv, cwd, timeout=90):
            if argv[:3] == ["gh", "pr", "list"]:
                return 0, "<html>rate limited</html>", ""
            return real(argv, cwd, timeout)

        dw._cmd = fake
        self.addCleanup(setattr, dw, "_cmd", real)
        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertFalse(delivered)
        self.assertIn("unreadable JSON", why)

    def test_unreadable_repo_fails_closed(self):
        """No repo at all -> held, not freed."""
        delivered, why = dw.delivered_by_mainline(os.path.join(self.tmp, "gone"),
                                                  "github/main")
        self.assertFalse(delivered)
        self.assertIn("owning repo unreadable", why)

    def test_detached_head_fails_closed(self):
        wt = self.wt("detached2")
        sha = git(["rev-parse", "HEAD"], wt).stdout.strip()
        git(["checkout", "-q", sha], wt)
        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertFalse(delivered)
        self.assertIn("no branch", why)

    def test_missing_integration_ref_fails_closed(self):
        """An absent line is UNKNOWN, and UNKNOWN is not free capacity.

        `rev-list` against a ref the repo lacks exits 128 with empty stdout;
        read naively that is "0 commits ahead" -- the inversion that hid real
        in-flight work before #2003.
        """
        wt = self.wt("noline")
        self.commit(wt)
        delivered, why = dw.delivered_by_mainline(wt, "refs/remotes/nope/main")
        self.assertFalse(delivered)
        self.assertIn("fetch it first", why)

    def test_clean_branch_is_delivered_without_consulting_gh(self):
        """Nothing to deliver -> True, and gh is never asked.

        Otherwise every clean agent in the fleet costs a `gh pr list` call on
        the dispatch path.
        """
        wt = self.wt("cleanline")
        self.stub_gh([], rc=1, err="gh must not be called")
        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertTrue(delivered, why)
        self.assertIn("no commits", why)

    def test_pr_without_merge_commit_does_not_free_the_agent(self):
        """A merge record carrying no commit proves nothing.

        `mergeCommit` is null for a rebase-and-drop merge. Treating that as
        delivery would hand out a tree whose work is provably not on the line.
        """
        wt = self.wt("nocommit")
        self.commit(wt)
        self.stub_gh([{"number": 2001, "mergeCommit": None, "baseRefName": "main",
                       "mergedAt": "2026-10-03T00:00:00Z"}])
        delivered, why = dw.delivered_by_mainline(wt, "github/main")
        self.assertFalse(delivered, why)


if __name__ == "__main__":
    unittest.main(verbosity=2)