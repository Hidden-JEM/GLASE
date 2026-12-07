# Contributing to GLASE

Thanks for your interest. GLASE is maintained by one person, so issues and pull
requests are reviewed on a best-effort basis. A reply can take a while, and not
every change will be accepted.

## Scope

- Windows (MSVC) and Linux (GCC) are supported. macOS is not, and forks are
  welcome to add it.
- GLASE targets an OpenGL 3.3 core context and Clay v0.14. See
  [README.md](README.md#supported-platforms-and-dependencies).

## Issues

Use [GitHub Issues](https://github.com/Hidden-JEM/GLASE/issues) for bugs and
feature ideas. For a bug, include your platform, GPU driver, GLASE version and
the smallest code that shows the problem. Report security problems privately,
as described in [SECURITY.md](SECURITY.md).

## Pull requests

1. Open an issue first for anything bigger than a small fix, so we can agree
   on the approach before you spend time on it.
2. From a fork, use any branch name. Inside this repository, branches are named
   `dev/HID-<issue>-<summary>`.
3. Open the pull request against `main` and add `Fixes #123` if it closes an
   issue.
4. The Linux and Windows CI jobs must pass. Add or update tests in `tests/` for
   any change in behaviour; [tests/README.md](tests/README.md) explains how to
   run them.
5. Pull requests are squash-merged.

By contributing, you agree that your work is released under the
[MIT License](LICENSE).
