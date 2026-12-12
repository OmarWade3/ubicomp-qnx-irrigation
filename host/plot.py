import csv
import matplotlib.pyplot as plt

def load(path):
    t, lat = [], []
    with open(path) as f:
        for row in csv.DictReader(f):
            t.append(int(row["t_ns"])); lat.append(float(row["latency_ms"]))
    t0 = t[0]
    return [(x - t0) / 1e9 for x in t], lat

fig, axes = plt.subplots(1, 2, figsize=(12, 4), sharey=True)
for ax, name in zip(axes, ["baseline", "fixed"]):
    t, lat = load(rf"C:\ubicomp\results\wcet_{name}.csv")
    miss = sum(1 for v in lat if v > 20)
    ax.scatter(t, lat, s=14)
    ax.axhline(20, color="red", linestyle="--", label="Deadline Di = 20 ms")
    ax.set_title(f"{name}: {miss} misses / {len(lat)}, max {max(lat):.1f} ms")
    ax.set_xlabel("time (s)"); ax.legend()
axes[0].set_ylabel("actuator response time (ms)")
plt.tight_layout()
plt.savefig(r"C:\ubicomp\results\latency_plot.png", dpi=150)
plt.show()