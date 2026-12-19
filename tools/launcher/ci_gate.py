#!/usr/bin/env python3
"""Wait until every required workflow passed on one exact commit.

Used by the release workflow: a build is published only after Build (the four
Windows configurations) and Static Analysis succeeded on the same SHA, and the
Living World portable checks too when they ran for that push. Prints the run id
of the Build workflow whose artifact will be packaged.
"""
from __future__ import annotations

import argparse
import json
import os
import sys
import time
import urllib.request
from typing import Callable

REQUIRED = ("Build", "Static Analysis")
OPTIONAL = ("Living World portable checks",)
Fetch = Callable[[str], dict]


class GateError(RuntimeError):
    pass


def github_fetch(url: str) -> dict:
    request = urllib.request.Request(url, headers={
        "Accept": "application/vnd.github+json",
        "Authorization": f"Bearer {os.environ['GITHUB_TOKEN']}",
        "X-GitHub-Api-Version": "2022-11-28",
        "User-Agent": "living-world-release-gate",
    })
    with urllib.request.urlopen(request, timeout=60) as response:
        return json.loads(response.read())


def evaluate(runs: list[dict], required=REQUIRED, optional=OPTIONAL) -> tuple[str, dict[str, dict]]:
    """Return ('pass'|'wait'|'fail', latest run per workflow name) for push runs of one SHA."""
    latest: dict[str, dict] = {}
    for run in runs:
        if run.get("event") != "push":
            continue
        name = run.get("name")
        key = (run.get("id", 0), run.get("run_attempt", 1))
        if name in latest and (latest[name].get("id", 0), latest[name].get("run_attempt", 1)) >= key:
            continue
        latest[name] = run
    for name in (*required, *optional):
        run = latest.get(name)
        if run is None:
            continue
        if run.get("status") != "completed":
            return "wait", latest
        if run.get("conclusion") != "success":
            return "fail", latest
    if any(name not in latest for name in required):
        return "wait", latest
    return "pass", latest


def wait_for(repo: str, sha: str, fetch: Fetch = github_fetch, timeout: float = 4 * 3600,
             interval: float = 60, sleep=time.sleep, clock=time.monotonic, log=print) -> int:
    deadline = clock() + timeout
    url = f"https://api.github.com/repos/{repo}/actions/runs?head_sha={sha}&per_page=100"
    while True:
        verdict, latest = evaluate(fetch(url).get("workflow_runs", []))
        summary = ", ".join(f"{n}={r.get('status')}/{r.get('conclusion')}" for n, r in sorted(latest.items()))
        log(f"[gate] {sha[:7]}: {verdict} ({summary})")
        if verdict == "pass":
            return int(latest["Build"]["id"])
        if verdict == "fail":
            raise GateError("a required workflow failed; nothing will be published")
        if clock() >= deadline:
            raise GateError("timed out waiting for required workflows")
        sleep(interval)


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", required=True)
    p.add_argument("--sha", required=True)
    p.add_argument("--timeout", type=float, default=4 * 3600)
    args = p.parse_args(argv)
    try:
        run_id = wait_for(args.repo, args.sha, timeout=args.timeout, log=lambda m: print(m, file=sys.stderr))
    except GateError as exc:
        print(f"::error::{exc}", file=sys.stderr)
        return 1
    print(run_id)
    return 0


if __name__ == "__main__":
    sys.exit(main())
