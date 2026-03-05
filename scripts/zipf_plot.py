#!/usr/bin/env python3
import sys
from collections import Counter

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


def main():
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <tokens_file> <output_png>")
        sys.exit(1)

    tokens_file = sys.argv[1]
    output_png = sys.argv[2]

    freq = Counter()
    with open(tokens_file, "r", encoding="utf-8") as f:
        for line in f:
            token = line.strip()
            if token:
                freq[token] += 1

    counts = sorted(freq.values(), reverse=True)
    ranks = np.arange(1, len(counts) + 1)
    freqs = np.array(counts, dtype=float)

    c_zipf = freqs[0]
    zipf_theoretical = c_zipf / ranks

    fig, ax = plt.subplots(figsize=(10, 6))
    ax.loglog(ranks, freqs, '.', markersize=2, alpha=0.6, label="Observed")
    ax.loglog(ranks, zipf_theoretical, '-', color='red', linewidth=1.5,
              label=f"Zipf (C={c_zipf:.0f})")
    ax.set_xlabel("Rank (log scale)")
    ax.set_ylabel("Frequency (log scale)")
    ax.set_title("Zipf's Law: Term Frequency Distribution")
    ax.legend()
    ax.grid(True, alpha=0.3)

    plt.tight_layout()
    plt.savefig(output_png, dpi=150)
    print(f"Saved plot to {output_png}")

    print(f"\nStats:")
    print(f"  Unique terms:  {len(counts)}")
    print(f"  Total tokens:  {sum(counts)}")
    print(f"  Most frequent: '{freq.most_common(1)[0][0]}' ({freq.most_common(1)[0][1]})")
    print(f"  Top 10: {freq.most_common(10)}")


if __name__ == "__main__":
    main()
