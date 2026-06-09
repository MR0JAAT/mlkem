from __future__ import annotations

import argparse
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd


def compute_summary(frame: pd.DataFrame, value_column: str, suffix: str) -> pd.DataFrame:
    rows = []
    for (algorithm, operation), group in frame.groupby(["algorithm", "operation"], sort=True):
        values = group[value_column].to_numpy(dtype=np.float64)
        rows.append(
            {
                "algorithm": algorithm,
                "operation": operation,
                f"mean_{suffix}": float(values.mean()),
                f"median_{suffix}": float(np.median(values)),
                f"min_{suffix}": float(values.min()),
                f"max_{suffix}": float(values.max()),
                f"std_{suffix}": float(values.std(ddof=1)) if len(values) > 1 else 0.0,
                f"variance_{suffix}": float(values.var(ddof=1)) if len(values) > 1 else 0.0,
                f"p95_{suffix}": float(np.percentile(values, 95)),
                f"p99_{suffix}": float(np.percentile(values, 99)),
            }
        )
    return pd.DataFrame(rows)


def save_plots(frame: pd.DataFrame, plots_dir: Path) -> None:
    plots_dir.mkdir(parents=True, exist_ok=True)

    box_frame = frame.copy()
    box_frame["label"] = box_frame["algorithm"] + " / " + box_frame["operation"]
    ordered_labels = sorted(box_frame["label"].unique())

    latency_data = [box_frame.loc[box_frame["label"] == label, "time_ns"].to_numpy() for label in ordered_labels]

    plt.figure(figsize=(max(10, len(ordered_labels) * 1.2), 6))
    plt.boxplot(latency_data, labels=ordered_labels, showfliers=False)
    plt.xticks(rotation=30, ha="right")
    plt.ylabel("Latency (ns)")
    plt.title("ML-KEM Latency Distribution")
    plt.tight_layout()
    plt.savefig(plots_dir / "latency_boxplot.png", dpi=200)
    plt.close()

    plt.figure(figsize=(10, 6))
    for operation, group in frame.groupby("operation", sort=True):
        plt.hist(group["time_ns"], bins=60, alpha=0.55, label=operation)
    plt.xlabel("Latency (ns)")
    plt.ylabel("Count")
    plt.title("Latency Histogram")
    plt.legend()
    plt.tight_layout()
    plt.savefig(plots_dir / "latency_histogram.png", dpi=200)
    plt.close()

    plt.figure(figsize=(10, 6))
    for operation, group in frame.groupby("operation", sort=True):
        plt.hist(group["cycles"], bins=60, alpha=0.55, label=operation)
    plt.xlabel("Cycles")
    plt.ylabel("Count")
    plt.title("Cycle Histogram")
    plt.legend()
    plt.tight_layout()
    plt.savefig(plots_dir / "cycles_histogram.png", dpi=200)
    plt.close()


def main() -> int:
    parser = argparse.ArgumentParser(description="Analyze ML-KEM benchmark results.")
    parser.add_argument("--input", default="output/results.csv", help="Raw CSV input file")
    parser.add_argument("--output-dir", default="output", help="Output directory")
    args = parser.parse_args()

    output_dir = Path(args.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)

    frame = pd.read_csv(args.input)
    if frame.empty:
        raise SystemExit("results.csv is empty")

    summary_ns = compute_summary(frame, "time_ns", "ns")
    summary_cycles = compute_summary(frame, "cycles", "cycles")

    summary_ns.to_csv(output_dir / "summary.csv", index=False)
    summary_cycles.to_csv(output_dir / "summary_cycles.csv", index=False)

    save_plots(frame, output_dir / "plots")

    metadata_path = output_dir / "analysis.json"
    with metadata_path.open("w", encoding="utf-8") as handle:
        json.dump({"rows": int(len(frame))}, handle, indent=2)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
