#!/usr/bin/env python3

import pandas as pd
import matplotlib.pyplot as plt
import seaborn as sns
from pathlib import Path
import numpy as np

# ----------------------------
# Config
# ----------------------------
CSV_PATH = Path(__file__).parent.parent / "results" / "raw_results.csv"
OUTPUT_DIR = Path(__file__).parent.parent / "plots"
OUTPUT_DIR.mkdir(exist_ok=True)

SCENARIOS = ["small", "medium", "large"]

sns.set_theme(
    style="whitegrid",
    context="talk",
)

LINE_COLOR = "tab:blue"
IQR_COLOR = "gray"
IDEAL_COLOR = "tab:orange"

# ----------------------------
# Load data
# ----------------------------
df = pd.read_csv(CSV_PATH)

# ----------------------------
# Helpers
# ----------------------------
def should_use_logy(values: pd.Series) -> bool:
    vmin = values.min()
    vmax = values.max()
    if vmin <= 0:
        return False
    return vmax / vmin > 10.0

# Amdahl fit removed: not used for current analysis.

# ----------------------------
# Aggregate statistics
# ----------------------------
agg = (
    df.groupby(["scenario", "threads"])
    .agg(
        median_time=("time_sec", "median"),
        p25_time=("time_sec", lambda x: x.quantile(0.25)),
        p75_time=("time_sec", lambda x: x.quantile(0.75)),
    )
    .reset_index()
)

# ----------------------------
# Plot 1: Time vs Threads
# ----------------------------
for scenario in SCENARIOS:
    df_s = agg[agg["scenario"] == scenario].copy()

    plt.figure(figsize=(10, 6))

    # IQR band (background)
    plt.fill_between(
        df_s["threads"],
        df_s["p25_time"],
        df_s["p75_time"],
        color=IQR_COLOR,
        alpha=0.25,
        label="25–75 percentile",
    )

    # Median line
    plt.plot(
        df_s["threads"],
        df_s["median_time"],
        marker=".",
        linewidth=2,
        markersize=6,
        color=LINE_COLOR,
        label="Median",
    )

    # Value labels
    for x, y in zip(df_s["threads"], df_s["median_time"]):
        plt.text(
            x,
            y,
            f"{y:.3f}",
            ha="center",
            va="bottom",
            fontsize=12,
        )

    plt.xlabel("Threads")
    plt.ylabel("Time [s]")
    plt.title(f"Execution Time vs Threads ({scenario})")
    plt.xticks(df_s["threads"])
    if should_use_logy(df_s["median_time"]):
        plt.yscale("log")
    plt.legend()
    plt.tight_layout()

    out = OUTPUT_DIR / f"time_vs_threads_{scenario}.png"
    plt.savefig(out, dpi=150)
    plt.close()

# ----------------------------
# Plot 2: Speedup vs Threads
# ----------------------------
for scenario in SCENARIOS:
    df_s = agg[agg["scenario"] == scenario].copy()

    base_time = df_s.loc[df_s["threads"] == 1, "median_time"].iloc[0]
    df_s["speedup"] = base_time / df_s["median_time"]
    df_s["speedup_p25"] = base_time / df_s["p75_time"]
    df_s["speedup_p75"] = base_time / df_s["p25_time"]

    plt.figure(figsize=(10, 6))

    # IQR band (derived from time IQR)
    plt.fill_between(
        df_s["threads"],
        df_s["speedup_p25"],
        df_s["speedup_p75"],
        color=IQR_COLOR,
        alpha=0.25,
        label="25–75 percentile",
    )

    plt.plot(
        df_s["threads"],
        df_s["speedup"],
        marker=".",
        linewidth=2,
        markersize=6,
        color=LINE_COLOR,
        label="Measured speedup",
    )

    # Ideal scaling (reference only)
    plt.plot(
        df_s["threads"],
        df_s["threads"],
        linestyle="--",
        color=IDEAL_COLOR,
        alpha=0.6,
        label="Ideal scaling",
    )

    # Note: Amdahl fit omitted for these plots per configuration

    plt.xlabel("Threads")
    plt.ylabel("Speedup")
    plt.title(f"Speedup vs Threads ({scenario})")
    plt.xticks(df_s["threads"])
    plt.legend()
    plt.tight_layout()

    out = OUTPUT_DIR / f"speedup_{scenario}.png"
    plt.savefig(out, dpi=150)
    plt.close()

# ----------------------------
# Plot 3: Efficiency
# ----------------------------
for scenario in SCENARIOS:
    df_s = agg[agg["scenario"] == scenario].copy()

    base_time = df_s.loc[df_s["threads"] == 1, "median_time"].iloc[0]
    df_s["speedup"] = base_time / df_s["median_time"]
    df_s["speedup_p25"] = base_time / df_s["p75_time"]
    df_s["speedup_p75"] = base_time / df_s["p25_time"]

    df_s["efficiency"] = df_s["speedup"] / df_s["threads"]
    df_s["efficiency_p25"] = df_s["speedup_p25"] / df_s["threads"]
    df_s["efficiency_p75"] = df_s["speedup_p75"] / df_s["threads"]

    plt.figure(figsize=(10, 6))

    plt.fill_between(
        df_s["threads"],
        df_s["efficiency_p25"],
        df_s["efficiency_p75"],
        color=IQR_COLOR,
        alpha=0.25,
        label="25–75 percentile",
    )

    plt.plot(
        df_s["threads"],
        df_s["efficiency"],
        marker=".",
        linewidth=2,
        markersize=6,
        color=LINE_COLOR,
    )

    plt.xlabel("Threads")
    plt.ylabel("Efficiency")
    plt.title(f"Thread Efficiency ({scenario})")
    plt.xticks(df_s["threads"])
    plt.ylim(0, 1.05)
    plt.tight_layout()

    out = OUTPUT_DIR / f"efficiency_{scenario}.png"
    plt.savefig(out, dpi=150)
    plt.close()

# ----------------------------
# Combined Speedup Overview
# ----------------------------
plt.figure(figsize=(10, 6))

for scenario in SCENARIOS:
    df_s = agg[agg["scenario"] == scenario].copy()
    base_time = df_s.loc[df_s["threads"] == 1, "median_time"].iloc[0]
    df_s["speedup"] = base_time / df_s["median_time"]
    plt.plot(
        df_s["threads"],
        df_s["speedup"],
        marker=".",
        linewidth=2,
        markersize=6,
        label=scenario,
    )

# Ideal scaling (reference only)
threads_all = sorted(agg["threads"].unique())
plt.plot(
    threads_all,
    threads_all,
    linestyle="--",
    color=IDEAL_COLOR,
    alpha=0.6,
    label="Ideal scaling",
)

plt.xlabel("Threads")
plt.ylabel("Speedup")
plt.title("Speedup vs Threads (All Scenarios)")
plt.xticks(threads_all)
plt.legend()
plt.tight_layout()

out = OUTPUT_DIR / "speedup_all_scenarios.png"
plt.savefig(out, dpi=150)
plt.close()

print(f"Plots saved to: {OUTPUT_DIR.resolve()}")
