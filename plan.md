# Review Plan

## Fixed in this pass

- Low: align CLI help and README with actual defaults. `--dir` defaults to the current directory, `--threads` defaults to `4`, `--result-file` defaults to `grep.txt`, and `--log-file` defaults to `grep.log`.
- Low: make the `process_file` empty-pattern test explicit as an internal API edge case, because the CLI rejects an empty pattern.
- Low: fix the malformed `.gitignore` line so `benchmark/requirements.txt` is unignored correctly.
- Medium CI/Docker: reduce Docker build context by ignoring local virtualenvs, caches, generated output, build trees, compile commands, and benchmark artifacts.
- Medium CI/Docker: remove `|| true` from the TSAN job so the job status reflects `ctest` failure while still being non-blocking via `allow_failure: true`.

## Still open

- High: directory traversal follows symlinked directories through `std::filesystem::status`, which can create recursive cycles.
- Medium: permission checks inspect mode bits directly instead of relying on real open/iteration failures, so they do not model UID/GID, ACLs, root, or capabilities accurately.
- Medium: CLI parse errors are collected but not printed by `main`, causing silent failures for users.
- Medium: result/log file write failures are printed to stderr but do not affect the process exit code.
- Medium: output is not fully deterministic because worker merge order is nondeterministic and result sorting has no filename tie-breaker.
