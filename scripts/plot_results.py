#!/usr/bin/env python3
"""Plot the results written by `drt --experiment DIR`.

Usage:  python3 scripts/plot_results.py results/results.csv
Writes error_vs_spp.png and time_vs_spp.png next to the CSV and prints the
fitted convergence slope of each curve (error ~ N^slope). Needs matplotlib and numpy.
"""
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")  # write files, no window
import matplotlib.pyplot as plt
import numpy as np


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "results/results.csv"
    out_dir = os.path.dirname(path) or "."
    rows = list(csv.DictReader(open(path, newline="")))
    samplers = list(dict.fromkeys(r["sampler"] for r in rows))

    def column(sampler, name):
        pts = sorted((int(r["spp"]), float(r[name])) for r in rows if r["sampler"] == sampler)
        return np.array([p[0] for p in pts]), np.array([p[1] for p in pts])

    # 1. Error vs N: whole image and penumbra only, log-log, with a 1/sqrt(N) guide line.
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.2), sharey=True)
    for ax, (key, title) in zip(axes, [("rmse_all", "whole image"), ("rmse_penumbra", "penumbra only")]):
        for s in samplers:
            n, e = column(s, key)
            ax.loglog(n, e, "o-", label=s)
        n, e = column(samplers[0], key)
        ax.loglog(n, e[0] / np.sqrt(n / n[0]), "k--", lw=1, label="1/sqrt(N)")
        ax.set_title(f"RMSE vs reference ({title})")
        ax.set_xlabel("samples per pixel N")
        ax.grid(True, which="both", alpha=0.3)
    axes[0].set_ylabel("RMSE")
    axes[0].legend()
    fig.tight_layout()
    fig.savefig(os.path.join(out_dir, "error_vs_spp.png"), dpi=150)

    # 2. Render time vs N (median of the repeats, bars from min to max).
    fig, ax = plt.subplots(figsize=(5.5, 4.2))
    for s in samplers:
        n, med = column(s, "seconds_median")
        _, lo = column(s, "seconds_min")
        _, hi = column(s, "seconds_max")
        ax.errorbar(n, med, yerr=[med - lo, hi - med], fmt="o-", capsize=3, label=s)
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_title("render time (median of repeats)")
    ax.set_xlabel("samples per pixel N")
    ax.set_ylabel("seconds")
    ax.grid(True, which="both", alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(os.path.join(out_dir, "time_vs_spp.png"), dpi=150)

    # Convergence slopes, fitted for N > 1. Plain Monte Carlo gives about -0.5.
    print(f"{'sampler':<12}{'slope all':>12}{'slope penumbra':>16}")
    for s in samplers:
        line = f"{s:<12}"
        for key in ("rmse_all", "rmse_penumbra"):
            n, e = column(s, key)
            keep = n > 1
            slope = np.polyfit(np.log(n[keep]), np.log(e[keep]), 1)[0]
            line += f"{slope:>12.2f}" if key == "rmse_all" else f"{slope:>16.2f}"
        print(line)
    print(f"Wrote plots to {out_dir}/")


if __name__ == "__main__":
    main()
