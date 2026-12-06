"""Fail unless a CTest JUnit report ran the expected tests and none skipped.

CTest counts a test that exits with SKIP_RETURN_CODE (77) as passed, so a CI
machine without an OpenGL context would otherwise go green without running
the render tests. Usage: check_ctest_junit.py REPORT TEST_NAME...
"""
import sys
import xml.etree.ElementTree as ET


def main(argv):
    if len(argv) < 3:
        print("usage: check_ctest_junit.py REPORT TEST_NAME...", file=sys.stderr)
        return 2
    report, expected = argv[1], set(argv[2:])
    cases = {case.get("name"): case for case in ET.parse(report).getroot().iter("testcase")}

    problems = []
    for name in sorted(expected - cases.keys()):
        problems.append(f"{name}: did not run")
    for name in sorted(cases.keys() - expected):
        problems.append(f"{name}: ran but is not in the expected list; update the workflow")
    for name in sorted(expected & cases.keys()):
        status = cases[name].get("status")
        if status != "run" or cases[name].find("failure") is not None:
            problems.append(f"{name}: status {status}")

    for problem in problems:
        print(f"::error::{problem}")
    if problems:
        return 1
    print(f"All {len(expected)} expected tests ran and passed: {', '.join(sorted(expected))}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
