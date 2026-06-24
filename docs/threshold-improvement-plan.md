# Threshold Hybrid Improvement Plan

**Branch:** `perf/bulk-read-threshold`
**Date:** 2026-06-24

---

## 1. Current State

The threshold hybrid dispatches inside `process_file()`:

- **Path A** (file ≤ 1 MiB): single `read()` into `std::string`, scan with `std::string_view`. One allocation per file, zero per-line copies.
- **Path B** (file > 1 MiB): `std::getline()` streaming loop — identical to pre-optimization baseline.

### What it achieved (20-iteration medians, search-only, 1 thread)

| Scenario | Ratio (thr/baseline) | Interpretation |
|---|---:|---|
| `regime_based/small_files` | **0.89×** | 11% faster |
| `regime_based/medium_files` | **0.89×** | 11% faster |
| `regime_based/large_files` | **0.96×** | 4% faster (Path B, noise floor) |
| `normalized/small_files` | **0.88×** | 12% faster |
| `normalized/medium_files` | **0.72×** | 28% faster |
| `normalized_tree/small_files_depth4` | **0.85×** | 15% faster |
| `normalized_tree/small_files_depth2` | **0.88×** | 12% faster |

At 16 threads on tree scenarios the win compounds to **0.37–0.50×** (50–63% faster) due to reduced allocator contention.

Two rejected alternatives: **mmap** (11.5× slower on small files — 4-syscall overhead dominates) and **chunked** (memmove overhead makes it worse than baseline everywhere).

The architectural win beyond speed: **peak per-thread memory drops from unbounded (up to 101 MiB) to 1 MiB**.

---

## 2. Analysis of the Two Review Documents

### Where they agree

| Point | Both documents say |
|---|---|
| Threshold hybrid is the only viable approach | ✓ |
| mmap is dead — syscall overhead kills small files | ✓ |
| 1 MiB is a reasonable default threshold | ✓ |
| SIMD/custom memchr: don't pursue without profiling evidence | ✓ |
| Pass file_size from scan phase is good but invasive | ✓ |
| Chunked approach has no redeeming regime | ✓ |
| Merge the branch as-is | ✓ |

### Where they disagree

| Point | Strategies Analysis | Strategy Review |
|---|---|---|
| **`\r\n` handling** | "Leave as-is — consistent between paths, not an optimization concern" | "Add stripping to both paths — 6 lines, correctness improvement vs `grep`" |
| **Threshold value** | "Keep 1 MiB, tuning should be workload-driven" | "Experiment with 256 KiB — might yield 2–3% further improvement for `node_modules`-style workloads" |
| **Raw `read()` for Path A** | Mentions `open()+read()+close()` as potentially faster but "probably not worth the complexity" | Does not mention it |
| **Deferred line-copy** (store `string_view`, copy after scan) | Not discussed | "Minor win, low priority — only if benchmarks confirm >5% of scan time" |

### Gaps in both documents

1. **No threshold sweep data.** Both speculate about optimal threshold but neither ran benchmarks at anything other than 1 MiB.
2. **`regime_based/large_files` anomaly unresolved.** The 2.2–4.5× slowdown is attributed to environmental drift but never confirmed with a controlled re-run.
3. **No file-size distribution profiling.** Neither document profiles what real target workloads look like (what % of files fall under 256 KiB, 512 KiB, 1 MiB, etc.).
4. **`handle_file_entry` already calls `fs::file_size()`** — both documents note the redundancy but neither quantifies the cost of the duplicate `tellg()` across 10,000 files.

---

## 3. Prioritized Improvement Proposals

Ranked by **(expected gain × feasibility) / risk**.

---

### #1: `\r\n` line-ending fix (both paths)

**Why first:** Correctness fix, not a speed optimization. Both paths currently include trailing `\r` in matched line content when scanning Windows-style files. This diverges from `grep` behavior and will surface as a user-visible bug the first time someone searches a CRLF codebase.

**Expected speedup:** ~0% (negligible — one branch per line). The value is correctness.

**Implementation complexity:** Trivial. 6 lines across both paths.

**Risk:** Very low. Behavior change is strictly more correct. Only risk is downstream consumers that expect the `\r` — unlikely for a search tool.

**Pseudocode:**

```cpp
// Path A — after computing line_end, before substr:
size_t line_len = line_end - pos;
if (line_len > 0 && buf[pos + line_len - 1] == '\r')
    --line_len;
const std::string_view line_sv = buf.substr(pos, line_len);

// Path B — after getline, before pattern match:
if (!line.empty() && line.back() == '\r')
    line.pop_back();
```

**Justification for rank:** Zero risk, trivial effort, fixes a real correctness gap. Do this first because it's an independent commit that doesn't interact with any performance work.

---

### #2: Threshold tuning experiment

**Why second:** Pure config change with measurable upside. The current 1 MiB was picked as "reasonable default." A sweep across `[256 KiB, 512 KiB, 1 MiB, 2 MiB, 4 MiB]` with the existing benchmark harness gives a data-driven answer in one afternoon.

**Expected speedup:** 2–5% on small/medium file scenarios if the optimum differs from 1 MiB. The Strategy Review estimates 2–3% for `node_modules`-style workloads at 256 KiB. The Strategies Analysis notes that files in 256 KiB–1 MiB still benefit from bulk-read, so going lower risks losing those gains.

**Implementation complexity:** Trivial. Change one `constexpr`. Run benchmarks. Pick the winner.

**Risk:** Low. If a different threshold regresses any scenario, keep 1 MiB. The experiment itself costs only benchmark time.

**Pseudocode:**

```cpp
// include/search_files.hpp — the only line that changes:
constexpr size_t BULK_READ_THRESHOLD = 256 * 1024;  // was 1 * 1024 * 1024
```

**Experiment protocol:**
1. For each threshold in `[256K, 512K, 1M, 2M, 4M]`:
2. Run full benchmark suite (all scenarios, 1T and 8T, 20 iterations)
3. Collect median search_time per (scenario, threads, threshold)
4. Pick threshold that minimizes geometric mean of ratios across all scenarios
5. If no threshold beats 1 MiB by >2%, keep 1 MiB

**Justification for rank:** High feasibility, data-driven, zero code complexity. The only cost is benchmark wall time. Should be done before any structural changes so we know the right number.

---

### #3: Pass `file_size` from scan phase to `process_file()`

**Why third:** Eliminates redundant work. `handle_file_entry()` already calls `fs::file_size()` to check `MAX_FILE_SIZE`, then discards the result. `process_file()` re-derives it via `tellg()` after opening with `ios::ate`. For 10,000 files, that's 10,000 unnecessary `tellg()` calls (~1 µs each = ~10 ms) plus 10,000 unnecessary seek-to-end-on-open operations.

**Expected speedup:** ~1–2% on small-file scenarios (10 ms saved across 10,000 files against a 86 ms baseline for `regime_based/small_files`). More importantly, it eliminates the `ios::ate` flag, which forces a seek-to-end on every `open()` — a non-trivial cost on spinning disks or network filesystems.

**Implementation complexity:** Medium. Changes the `FilePaths` type from `std::vector<fs::path>` to `std::vector<std::pair<fs::path, size_t>>`, touching `handle_file_entry`, `scan_dir`, `collect_file_paths`, `process_files_with_thread_pool`, and `process_file`.

**Risk:** Low-medium. Larger blast radius than proposals #1 and #2. Type change propagates through the scan→search pipeline. No correctness risk — the size is already validated in the scan phase.

**Pseudocode:**

```cpp
// include/search_files.hpp
struct FileEntry {
    fs::path path;
    size_t size;  // from fs::file_size() in scan phase
};
using FilePaths = std::vector<FileEntry>;

// handle_file_entry — change last line:
out.files.push_back({path, static_cast<size_t>(size)});

// process_file — new signature:
ProcessFileResult process_file(const fs::path& file_path, size_t known_size, const std::string& pattern)
{
    if (known_size == 0) return {0, {}, std::nullopt};

    // No ios::ate needed — we already know the size
    std::ifstream file(file_path, std::ios::binary);
    if (!file.is_open())
        return {0, {}, ErrorLogEntry{scan_err::file_open_failure, "Cannot open file: " + file_path.string()}};

    if (known_size <= BULK_READ_THRESHOLD) {
        // Path A — no seekg(0) needed, file opened at position 0
        std::string buffer(known_size, '\0');
        file.read(buffer.data(), known_size);
        // ... rest unchanged ...
    } else {
        // Path B — no seekg(0) needed
        // ... getline loop unchanged ...
    }
}

// worker_atomic — update call site:
ProcessFileResult result = process_file(files[file_index].path, files[file_index].size, pattern);
```

**Justification for rank:** Real but modest gain, cleaner architecture (single source of truth for file size), but the type change touches 5+ functions. Do this after #1 and #2 are merged so it lands on a stable base.

---

### Honorable mentions (not ranked — lower priority)

**Deferred line-copy in Path A** — Store `string_view` during scan, copy to `std::string` after. Only matters if matched-line copies are >5% of scan time. Benchmark first; likely negligible since matched lines are rare by definition.

**Raw `read()` instead of `ifstream::read()` for Path A** — Replace `ifstream` with `open()+read()+close()` for Path A only. Saves the `streambuf` construction overhead. Marginal gain, adds C/C++ I/O mixing. Not worth it unless profiling shows `ifstream` construction as a hotspot.

---

## 4. What NOT to Do

### mmap for small files — REJECT

**Why:** 11.5× slower than baseline on small files. The 4-syscall overhead (`open`, `fstat`, `mmap`, `madvise`) is ~1.2–2.0 µs per file, which dominates when actual I/O is microseconds. Only competitive on large files (0.84× at 1T) — exactly where `getline` already works fine. Platform-specific (POSIX-only), adds SIGBUS risk, complicates error handling. The Strategies Analysis buried this with data; the Strategy Review confirmed it. Dead end.

### SIMD-accelerated newline scan — REJECT (premature)

**Why:** The current `string_view::find('\n')` already delegates to optimized `memchr` on most libstdc++ implementations. SIMD (`_mm256_cmpeq_epi8`) would help only on files with very long lines — the opposite of the small-file, short-line workload where the threshold hybrid wins. Platform-specific (AVX2), adds code complexity, and the scan loop is not the bottleneck (filesystem metadata is). Profile first; if `find('\n')` shows up in `perf top`, reconsider.

### Chunked read with carry buffer — REJECT

**Why:** Strictly worse than threshold on every measured metric. The `memmove` for carry-buffer management adds overhead that negates I/O savings. For small files it degenerates to "one chunk plus useless carry logic." For large files the carry branching and copies add 18% overhead. No regime where it outperforms both `getline` and bulk-read. The worst of both worlds.

### Runtime-configurable threshold — REJECT (for now)

**Why:** `constexpr` is sufficient. No user has asked for this. Adding a CLI flag or config file option adds parsing, validation, documentation, and testing surface. When a user actually needs it, it's a 10-minute change. YAGNI.

### Classic Mac `\r`-only line endings — REJECT

**Why:** Extinct format. Not produced by any modern OS or editor. Handling it adds a scan for `\r` without `\n` — complexity for zero real-world benefit.

---

## 5. Recommended Next Steps

### Immediate (this branch, before merge)

1. **Implement `\r\n` fix** (Proposal #1) as a separate commit on this branch. 6 lines, independent of performance work. Verify with a synthetic CRLF test file.

2. **Re-run `regime_based/large_files`** on both `perf-roadmap-final` and `perf/bulk-read-threshold` from a cold boot to confirm the 2.2–4.5× anomaly is environmental. If it persists, diagnose before merging.

3. **Merge the branch** once #1 is committed and #2 is confirmed non-regression.

### Follow-up (next branch, after merge)

4. **Threshold tuning experiment** (Proposal #2). Sweep `[256K, 512K, 1M, 2M, 4M]`, pick the winner. One afternoon of benchmark time. Commit the config change.

5. **Pass file_size from scan** (Proposal #3). Separate PR — larger blast radius, clean architectural improvement. Land on top of the tuned threshold.

### Explicitly deferred

- Deferred line-copy: benchmark to confirm it matters first.
- Raw `read()` for Path A: profile to confirm `ifstream` overhead is measurable first.
- SIMD, mmap, chunked: dead. Don't revisit without new evidence.
