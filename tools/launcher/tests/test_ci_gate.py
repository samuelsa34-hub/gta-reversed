import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import ci_gate  # noqa: E402


def run(name, status="completed", conclusion="success", id=1, event="push", attempt=1):
    return {"name": name, "status": status, "conclusion": conclusion, "id": id, "event": event, "run_attempt": attempt}


class GateTests(unittest.TestCase):
    def test_pass_requires_build_and_static_analysis(self):
        self.assertEqual(ci_gate.evaluate([run("Build", id=5)])[0], "wait")
        verdict, latest = ci_gate.evaluate([run("Build", id=5), run("Static Analysis", id=6)])
        self.assertEqual(verdict, "pass")
        self.assertEqual(latest["Build"]["id"], 5)

    def test_pull_request_runs_are_ignored(self):
        runs = [run("Build", event="pull_request"), run("Static Analysis", event="pull_request")]
        self.assertEqual(ci_gate.evaluate(runs)[0], "wait")

    def test_failure_and_pending(self):
        base = [run("Build", id=1), run("Static Analysis", id=2)]
        self.assertEqual(ci_gate.evaluate(base + [run("Living World portable checks", conclusion="failure", id=3)])[0], "fail")
        self.assertEqual(ci_gate.evaluate(base + [run("Living World portable checks", status="in_progress", conclusion=None, id=3)])[0], "wait")
        self.assertEqual(ci_gate.evaluate([run("Build", conclusion="cancelled"), run("Static Analysis", id=2)])[0], "fail")

    def test_latest_attempt_wins(self):
        runs = [run("Build", conclusion="failure", id=7, attempt=1), run("Build", id=7, attempt=2), run("Static Analysis", id=8)]
        self.assertEqual(ci_gate.evaluate(runs)[0], "pass")

    def test_wait_for_polls_until_pass_or_timeout(self):
        answers = iter([{"workflow_runs": [run("Build", status="queued", conclusion=None, id=9)]},
                        {"workflow_runs": [run("Build", id=9), run("Static Analysis", id=10)]}])
        sleeps = []
        rid = ci_gate.wait_for("o/r", "a" * 40, fetch=lambda url: next(answers), sleep=sleeps.append, log=lambda m: None)
        self.assertEqual((rid, len(sleeps)), (9, 1))
        t = iter(range(0, 100000, 1000))
        with self.assertRaises(ci_gate.GateError):
            ci_gate.wait_for("o/r", "a" * 40, fetch=lambda url: {"workflow_runs": []}, timeout=5,
                             sleep=lambda s: None, clock=lambda: next(t), log=lambda m: None)


if __name__ == "__main__":
    unittest.main()
