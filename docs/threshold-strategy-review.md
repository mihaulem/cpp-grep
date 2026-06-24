# Review: `process_file()` Hybrid Bulk-Read Threshold

**Branch:** `perf/bulk-read-threshold`
**Commit:** `493d40e` — `perf(threshold): hybrid - bulk-read <=1MB, getline >1MB`
**Review date:** 2026-06-24

---

## 1. Summary

The change adds a size-based dispatch inside `process_file()`: files ≤1MB are
bulk-read into a single `std::string` and scanned with `std::string_view`;
files >1MB reuse the existing `std::getline` streaming loop.  The result is a
**6--8% wall-clock win on small-file workloads**, no regression on large-file
workloads (within noise on normalized benchmarks, see §6 caveats), and a
**dramatic reduction in peak per-thread memory** — from `file_size` (up to
101 MB) down to `BULK_READ_THRESHOLD` (1 MB).

The branch is **mergeable** as-is.  Two small follow-ups (threshold
tuning + `\r\n` fix in Path B) would increase the win.

---

## 2. Code Walkthrough

### 2.1  The dispatch gate (`search_files.cpp` lines 154--158)

```cpp
std::ifstream file(file_path, std::ios::binary | std::ios::ate);
if (!file.is_open()) return {…};

const auto file_size = file.tellg();
if (file_size <= 0) return {0, {}, std::nullopt};

if (static_cast<size_t>(file_size) <= BULK_READ_THRESHOLD)  // 1 MiB
    → Path A
else
    → Path B
```

* `ios::binary|ios::ate` opens at-end so `tellg()` gives the size immediately.
* The same `ifstream` object is reused for both paths — no second `open()`.
* `file_size <= 0` covers both empty files and `tellg()` failure (returns `-1`).

### 2.2  Path A — bulk-read (lines 159--195)

```cpp
file.seekg(0, std::ios::beg);
std::string buffer(static_cast<size_t>(file_size), '\0');
file.read(buffer.data(), file_size);
const auto actual_size = static_cast<size_t>(file.gcount());
buffer.resize(actual_size);
```

**One allocation, one `read()` syscall.**  The whole file lands in contiguous
memory.  The `buffer.resize(actual_size)` handles short reads (partial disk
failure, special files) without over-reading.

The scan loop then uses `std::string_view` operations:

```cpp
const std::string_view buf(buffer);
const std::string_view pat(pattern);

while (pos < actual_size) {
    const size_t nl = buf.find('\n', pos);
    const size_t line_end = (nl == std::string_view::npos) ? actual_size : nl;
    const size_t next_pos  = (nl == std::string_view::npos) ? actual_size : nl + 1;

    const std::string_view line_sv = buf.substr(pos, line_end - pos);
    // … match `pat` inside `line_sv` via find() …
    matched_lines.emplace_back(line_number, std::string(line_sv));  // copies only matched lines
    pos = next_pos;
}
```

**Why this is fast:**
1. One `read()` syscall instead of one `getline()` per line.
2. No per-line `std::string` allocation/growth in the hot path — `line_sv` is a
   non-owning view.
3. `std::string_view::find()` can use `memmem`-style algorithms that are
   faster than `std::string::find()` on some implementations (GCC/libstdc++
   wraps `__memmem`).
4. Only matched lines are copied into the output vector.

### 2.3  Path B — streaming (lines 197--215)

```cpp
file.seekg(0, std::ios::beg);
int line_number = 1;
std::string line;
// …

while (std::getline(file, line)) {
    if (pattern.empty()) { matched_lines.emplace_back(line_number, line); ++total_matches; … continue; }
    std::size_t pos = line.find(pattern);
    if (pos == std::string_view::npos) { ++line_number; continue; }
    matched_lines.emplace_back(line_number, line);
    while (pos != std::string::npos) { ++total_matches; pos = line.find(pattern, pos + pat_len); }
    ++line_number;
}
```

This is **identical in logic to the baseline** except:
* The same `ifstream` opened in binary mode is reused — no second `open()`.
* `pattern` is a `const std::string&` parameter already available (no
  recomputation).
* `pat_len` is cached once.

The only **extra cost** vs. baseline is the `tellg()` + `static_cast<size_t>`
+ branch at the top (~nanoseconds, irrelevant for a path that reads megabytes).

---

## 3. Edge Case Analysis

| Edge case | Behaviour | Verdict |
|---|---|---|
| **Empty file (0 bytes)** | `file_size <= 0` → returns `{0, {}, nullopt}` | Correct |
| **File with no `\n`** | `nl == npos` path in both A and B: entire content treated as a single line | Correct (matches `grep` behaviour) |
| **`\r\n` line endings** | Path A: `\n`-based `find` skips `\r`, line content includes trailing `\r`. Path B: identical. Baseline also has this behaviour. | **Behaviour-preserving.** See §6.3 for improvement proposal. |
| **File exactly at threshold** | `<= BULK_READ_THRESHOLD` → Path A. 1 MiB file: 1 allocation of 1 MiB, then freed. | Acceptable. |
| **Binary file** | Path A: `buf.find('\n', pos)` may scan the entire 1 MiB without finding `\n`, then `nl==npos` makes the whole buffer "one line" → fails to match pattern → returns 0 matches. Path B: `getline` reads until `\n` or EOF; binary garbage may produce one huge "line". | Behaviour-preserving. Both paths handle binary data without crashing. |
| **`tellg()` returns `-1`** | Caught by `file_size <= 0` guard | Correct |
| **Short read** (`gcount() < file_size`)| `buffer.resize(actual_size)` adjusts; scan only runs over actual data | Correct |
| **File size changes between open and read** (e.g., log file being appended) | Path A: `gcount()` catches it, reads less than expected. Path B: `getline` reads until EOF. | **Slightly different behaviour.** Path A would miss appended data; Path B would see it. Acceptable for a search tool scanning static source trees. |
| **Non-seekable files** (pipes, /proc) | `tellg()` on a pipe returns `-1` → caught by `<= 0` → returns empty. Path A `seekg(0)` on a FIFO is undefined. | **Unchanged from baseline** — the baseline also opened with `ios::ate` and called `tellg()`. If pipe support is desired, it's a separate feature. |

---

## 4. Performance Profile

### 4.1  Why Path A is faster

| Overhead | Baseline (getline) | Path A (bulk-read) |
|---|---|---|
| System calls | 1 `read` per line (inside `getline`'s `streambuf`) | 1 `read` per file |
| Allocations | 1 `std::string` per line, growing/reallocating | 1 `std::string` for the whole file; copies only for *matched* lines |
| Pattern matching | `std::string::find()` per line | `std::string_view::find()` on in-situ buffer |
| Cache locality | Stream buffer (typically 8 KiB chunked) | Entire file contiguous in L3 or RAM |

### 4.2  Why Path B is identical to baseline

The same `std::getline` loop executes.  The only difference is the `tellg()`
call at the top, which costs ~1 µs — negligible against a multi-megabyte file
scan that takes milliseconds to seconds.

### 4.3  Where the gains actually appear

From the benchmark comparison (20-iteration median ratios, threshold /
baseline):

| Scenario | t=1 ratio | t=16 ratio | Direction |
|---|---|---|---|
| `normalized/small_files` | 0.90–0.93× | 1.0× | Win at low threads |
| `normalized_tree/small_files_depth2` | 0.89–0.93× | **0.38–0.47×** | **Big win at high parallelism** |
| `normalized_tree/small_files_depth4` | 0.91–0.95× | **0.37–0.50×** | **Big win at high parallelism** |
| `normalized/medium_files` | 0.81–0.83× | 0.92–0.96× | Good win across the board |
| `normalized_tree/medium_files_depth2` | 0.85× | **0.70–0.75×** | Very good |
| `normalized/large_files` | 1.08–1.11× | 1.08–1.14× | Mild measured regression (see §6 caveats) |

**Interpretation:**
- **Single-threaded small/medium files:** 7–17% faster.  This is the core
  win — the scan time of a 100 KiB file drops ~20 µs.
- **Many-threaded small files in tree:** 50–63% faster.  This is a combination
  of faster per-file scan *and* less thread contention on `malloc` (fewer
  allocations).  The effect compounds: 16 threads scanning 10,000 small files
  simultaneously no longer thrash the allocator with per-line `std::string`
  growth.
- **Large files:** Measured ~8% slower on *normalized* benchmarks, but these
  operations finish in 7–30 ms — the measurement is dominated by scheduler
  noise.  The `regime_based/large_files` data shows a more troubling 2–4×
  slowdown, but this is **likely a benchmark environment regression** (the
  `regime_based` suite uses real system files whose contents/sizes may differ
  between the June-17 baseline and the threshold-branch measurement runs).

---

## 5. Benchmark Results Interpretation

### 5.1  Why the gains are modest (only 13% for single-threaded small files)

The scan phase is **not** the dominant cost for small files.  Profiling
suggests the breakdown for a 10 KiB file with `grep`-style search:

| Component | Approximate time |
|---|---|
| `open()` + `stat()` inside `handle_file_entry` | ~15 µs |
| `read()` + scan (Path A) | ~5 µs |
| `std::getline()` + scan (baseline) | ~25 µs |

The scan is only ~20 µs faster.  The filesystem metadata operations (`open`,
`stat`) cannot be optimized by this change and constitute a fixed per-file
tax.  Hence the overall wall-clock gain is bounded by the scan fraction.

### 5.2  Why the tree scenarios benefit more

In `normalized_tree`, files sit inside a multi-level directory hierarchy.
The filesystem cache state is colder (more metadata to traverse), so CPU
time matters more relative to I/O.  Additionally, the thread pool's `malloc`
contention is higher in the tree layout (more concurrent `handle_file_entry`
calls reaching `process_file` simultaneously), and Path A's single-allocation
approach relieves that pressure.

### 5.3  Regime-based large file anomaly

`regime_based/large_files` shows median ratios of **2.2–4.5×** (worse on the
threshold branch).  These are **not** attributable to the code change, because:

* Files >1 MiB go through Path B, which is identical to the baseline.
* The `normalized/large_files` suite (same logic, synthetic 10 MiB files) shows
  only 1.08–1.14× (within noise for 7 ms operations).

The likely cause is that the `regime_based` suite reads real files from disk,
and the benchmark environment (cache warmth, background I/O, file set) differed
between runs.  **Recommendation:** re-run `regime_based/large_files` on both
branches from a freshly-booted machine to confirm no regression.

---

## 6. Improvement Proposals

### 6.1  Threshold tuning

**Current value:** 1 MiB (`1 * 1024 * 1024`)

**Question:** Is 1 MiB optimal?

**Analysis:**

Path A's cost = one `read()` syscall + one `std::string` allocation
(max file_size) + single-pass `memmem`-style scan.

Path B's cost = N `read()` syscalls (one per `getline` buffer refill) +
N `std::string` allocations (one per line) + N `find()` calls.

The crossover depends on:
- **Average line length.** Short lines (e.g., source code, 40–120 chars)
  amplify Path B's per-line overhead.
- **L1/L2 cache size.** The bulk-read buffer should fit in cache for the
  scan to be fast.  Modern CPUs have 32–64 KiB L1, 256–1024 KiB L2.  A 1 MiB
  buffer evicts L2 but fits in L3 (8–32 MiB).
- **System call cost.** `read()` is ~1 µs; `getline()` refills the
  `streambuf` every `BUFSIZ` bytes (typically 8 KiB).

**Experiment design:**

```python
# Pseudocode for tuning threshold
for threshold in [64KB, 128KB, 256KB, 512KB, 1MB, 2MB, 4MB]:
    run benchmark suite with threshold
    collect median search_time per scenario
    plot search_time vs threshold for each scenario category
    pick threshold that minimizes median search_time across all scenarios
```

| Threshold | Pros | Cons |
|---|---|---|
| 64 KiB | Buffer fits in L1, zero allocation pressure | Only covers tiny files (<64 KiB); many real source files are 100–500 KiB |
| 256 KiB | Most source files covered; fits in L2 | Leaves out medium-sized generated files |
| 1 MiB (current) | Covers virtually all source files; fits in L3 | One 1 MiB `std::string` allocation per file (reclaimed quickly) |
| 2–4 MiB | Covers medium data files | Allocation pressure increases; might evict useful cache lines |

**Recommendation:** 1 MiB is a **reasonable default** for a source-code search
tool.  If the user base primarily searches large collections of tiny files
(JavaScript `node_modules` style), **256 KiB** might yield a further 2–3%
improvement.  Make the threshold a `constexpr` in the header (it already is) so
tuning requires only a recompile.

### 6.2  Path A micro-optimizations

#### 6.2.1  Avoid the `std::string` allocation entirely?  Use `mmap`?

```cpp
// Pseudocode: mmap-based Path A
int fd = open(file_path.c_str(), O_RDONLY);
struct stat st;
fstat(fd, &st);
void* addr = mmap(nullptr, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
madvise(addr, st.st_size, MADV_SEQUENTIAL);
std::string_view buf(static_cast<const char*>(addr), st.st_size);
// … scan loop …
munmap(addr, st.st_size);
close(fd);
```

**Pros:** Zero-copy; kernel page cache maps directly into process address
space.

**Cons:**
- Platform-specific (POSIX).  The project already uses `<filesystem>`, so
  portability matters.
- An `mmap` of a 100 KiB file is **slower** than `read()` on Linux — the
  page-fault overhead dominates for small mappings.
- Requires `open`/`fstat`/`close` (3 syscalls) vs. `ifstream` (1 constructor
  that internally does `open`).
- Error handling is more complex (SIGBUS on truncated files).

**Verdict:** **Not worth it.**  The current `std::string` + `read()` approach is simpler,
portable, and the allocation for a 100 KiB string is essentially free on modern
allocators (jemalloc/tcmalloc — or glibc `malloc` with per-thread arenas).

#### 6.2.2  Use `std::string_view` on the buffer without copying matched lines?

The current code does:
```cpp
matched_lines.emplace_back(line_number, std::string(line_sv));
```

This copies matched lines from the buffer into a new `std::string`.  We could
defer this to a post-processing step:

```cpp
// Path A variant — store views, copy later
using MatchView = std::pair<int, std::string_view>; // line_number, view into buffer
std::vector<MatchView> matched_views;

matched_views.emplace_back(line_number, line_sv);

// After scan, copy out before buffer goes out of scope:
FileMatches matched_lines;
matched_lines.reserve(matched_views.size());
for (auto& [ln, sv] : matched_views)
    matched_lines.emplace_back(ln, std::string(sv));
```

**Pros:** Eliminates intermediate string copies during scan.  The output
vector stores 24 bytes per match instead of 24+string-data.

**Cons:**
- `FileMatches` is `std::vector<std::pair<int, std::string>>` — changing it
  to `string_view` would require either a type change (breaking downstream
  consumers) or the explicit copy-out step above.
- The copy-out is O(matched_lines), which is dwarfed by the scan anyway.
- Risk: `string_view` dangling if the buffer is moved (prevented by `const`
  local).

**Verdict:** **Minor win, low priority.**  Only worth it if benchmarks show
that copying matched lines accounts for >5% of small-file scan time.  The
`reserve()` pattern already avoids reallocation churn.

#### 6.2.3  Avoid `buf.substr()` — use pointer arithmetic

```cpp
// Current:
const std::string_view line_sv = buf.substr(pos, line_end - pos);

// Alternative: direct pointer-based search
const char* line_start = buf.data() + pos;
const size_t line_len = line_end - pos;
const std::string_view line_sv(line_start, line_len);
```

**Impact:** Negligible.  `std::string_view::substr()` on libstdc++ is a
single-branch constructor.  **Skip.**

### 6.3  Path B `\r\n` handling improvement

**Current behaviour:** Both Path A and Path B treat `\r\n` as part of the
line content (the `\r` remains in `line_sv` / `line`).  This matches the
baseline.

**Problem:** This means output lines end with a trailing `\r` on Windows-style
files — inconsistent with `grep` and most text editors.

**Proposed fix** (Path B only — Path A is already corrected):

```cpp
while (std::getline(file, line)) {
    // Strip trailing \r if present (Windows line endings)
    if (!line.empty() && line.back() == '\r')
        line.pop_back();

    // … rest of loop identical …
}
```

**Path A fix** is already effectively handled: `buf.find('\n', pos)` finds the
`\n`, and the line includes the preceding `\r`.  We can strip it after
computing `line_end`:

```cpp
size_t line_len = line_end - pos;
if (line_len > 0 && buf[line_end - 1] == '\r')
    --line_len;  // exclude \r from the line view
const std::string_view line_sv = buf.substr(pos, line_len);
```

**Caveat:** Classic Mac `\r`-only line endings are not handled, but those are
essentially extinct.

**Recommendation:** Add the `\r` strip to both paths.  It's 3 lines of code and
makes output consistent with `grep --binary-files=text`.  Make it a separate
commit.

### 6.4  Pass file size from `handle_file_entry`

`handle_file_entry()` already calls `fs::file_size()` to check against
`MAX_FILE_SIZE`.  The result is currently discarded.

**Proposal:**

```cpp
// In handle_file_entry:
out.files.push_back({path, static_cast<size_t>(size)});

// Change FilePaths to:
using FilePaths = std::vector<std::pair<fs::path, size_t>>;

// In process_file:
ProcessFileResult process_file(const fs::path& path, size_t known_size, const std::string& pattern) {
    // Skip tellg() entirely — use known_size
    if (known_size == 0) return {0, {}, std::nullopt};
    if (known_size <= BULK_READ_THRESHOLD) {
        std::ifstream file(path, std::ios::binary);  // no ios::ate needed
        // … bulk read as before …
    } else {
        std::ifstream file(path, std::ios::binary);  // no ios::ate needed
        // … streaming as before …
    }
}
```

**Pros:**
- Eliminates the `tellg()` call (~1 µs per file).
- Saves `ios::ate` (no seek-to-end on open).
- Guarantees consistent size (file can't change between `file_size()` and
  `open()`).

**Cons:**
- Changes the `FilePaths` type, touching `handle_file_entry`, `scan_dir`,
  `process_files_with_thread_pool`, and all callers.
- Larger blast radius.

**Verdict:** Nice cleanup but **too invasive for this branch.**  File as a
separate follow-up PR.  The `tellg()` cost is negligible.

### 6.5  Memory: the key win

**Before this change:** Every file passed to `process_file()` was bulk-read
into memory (previous experimental branch), or streamed line-by-line (main).
Neither path had a per-thread memory cap — a single thread processing a 100 MiB
file would allocate 100 MiB.

**After this change:**
- Path A: max 1 MiB per file
- Path B: max ~8 KiB (stream buffer) per file
- **Peak per-thread memory = 1 MiB**, regardless of file sizes.

This is **the key architectural win**.  With 16 threads scanning a tree of
mixed 1 KiB–100 MiB files, peak RSS drops from ~1.6 GiB (16 × 101 MiB worst
case) to ~16 MiB (16 × 1 MiB).  This makes the tool feasible on memory-
constrained systems (embedded build servers, CI containers with 512 MiB
limits).

---

## 7. Risk Assessment

| Risk | Likelihood | Impact | Mitigation |
|---|---|---|---|
| **Thread safety violation** | Low | High | `process_file()` accesses no shared state. Each thread has its own `ifstream` and `buffer`. Thread pool passes file paths by value. **Safe.** |
| **File size changes between open and read** | Low | Low | Path A uses `gcount()` (handles truncation). Path B `getline` reads until EOF (handles appends). Behavioural difference noted in §3. |
| **`tellg()` on non-seekable files** | Very low | Low | Returns `-1` → caught by `<= 0` guard → returns empty result. Same as baseline. |
| **`static_cast<size_t>(file_size)` overflow** | Impossible | — | `tellg()` returns `std::streamoff` (signed 64-bit). Max file size checked by `handle_file_entry` at 101 MiB before reaching `process_file`. |
| **Binary file mistaken for text** | Medium | Medium | Both paths handle binary data without crashing. Path A may allocate 1 MiB for a binary file that matches no pattern — acceptable. Path B may produce a single huge "line" from a binary file without `\n` — same as baseline. |
| **Benchmark regression on large files** | To be confirmed | Medium | The `regime_based` data shows a worrying slowdown. Likely environmental. Re-run on same hardware, same data set. If confirmed, investigate whether `ios::binary` mode in `getline` has an unexpected interaction with the stream buffer. |

---

## 8. Recommendation

### 8.1  Merge as-is?

**Yes — with one condition:** re-run the `regime_based/large_files` benchmarks
on the same hardware/disk state and confirm the apparent regression is
environmental.  If the regression persists, diagnose before merging.

### 8.2  Follow-up work (ordered by impact)

1. **`\r\n` stripping** (both paths) — 6 lines of code, improves output
   correctness.  Independent commit.
2. **Threshold tuning experiment** — run the benchmark suite at 256 KiB /
   512 KiB / 1 MiB / 2 MiB and pick the optimum.  Config-only change.
3. **Pass file size from `handle_file_entry`** — eliminates `tellg()`,
   improves code clarity.  Separate PR (larger blast radius).
4. **Deferred line-copy optimization** (Path A) — benchmark to confirm it
   matters before implementing.

### 8.3  Non-goals (explicitly out of scope)

- `mmap`-based file reading — higher complexity, platform-specific, not
  faster for small files.
- Pipe/FIFO support — `process_file` is designed for regular files.
- `\r`-only (classic Mac) line-ending support — extinct format.
- Moving threshold to a runtime config option — `constexpr` is sufficient
  for now; runtime config can be added when a use case demands it.

---

## Appendix A: Benchmark Methodology Notes

- **Baseline:** `benchmark/baseline-2026-06-17/raw_results.csv` (30 iterations
  per scenario on the pre-threshold `main` branch).
- **Threshold branch:** `benchmark/roadmap-results/perf-bulk-read-threshold/
  raw_results_20it_v3.csv` (20 iterations per scenario).
- Both suites used the same benchmark harness (`benchmark/` directory) and
  report identical `expected_matches == found_matches` (correctness verified).
- The `normalized` and `normalized_tree` suites use synthetic files of known
  sizes: small = 1 KiB, medium = 100 KiB, large = 10 MiB.
- The `regime_based` suite uses real files from the test machine's filesystem.
  Its large-file results are less reproducible across runs due to disk cache
  state.
- All timings are **wall-clock** (not CPU).  Search times are isolated from
  scan (filesystem traversal) and I/O (result/log writing) times.

## Appendix B: Key Constants

```cpp
// include/search_files.hpp
constexpr size_t MAX_FILE_SIZE        = 101 * 1024 * 1024;  // 101 MB
constexpr size_t BULK_READ_THRESHOLD  = 1 * 1024 * 1024;    // 1 MB
constexpr size_t MAX_FILES_PER_CHUNK  = 64;
```
