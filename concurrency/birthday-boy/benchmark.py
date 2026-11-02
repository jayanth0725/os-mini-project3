import subprocess
import time
import random
import numpy as np
import matplotlib.pyplot as plt

def run_benchmark(V, E, N, T, iterations=5):
    total_time = 0
    for _ in range(iterations):
        edges_list = []
        # Reverse chain to force exactly 1 distance update per Bellman-Ford iteration
        for i in range(V-1, 0, -1):
            edges_list.append(f"{i-1} {i}")

        # Fill the remaining edge quota with random self-loops to prevent shortcuts
        while len(edges_list) < E:
            v = random.randint(0, V-1)
            edges_list.append(f"{v} {v}")
        
        input_data = f"{V} {E} {N} {T}\n" + "\n".join(edges_list) + "\n"

        start = time.perf_counter()
        subprocess.run(["./birthday-boy"], input=input_data, text=True, capture_output=True)
        total_time += (time.perf_counter() - start)
    return total_time / iterations

IIIT_USERNAME = "jayanth.raveendra"

# Runtime vs V (Fixed T=4)
V_vals = [100, 500, 1000, 2000, 5000]
runtimes_v = []
for V in V_vals:
    E = V * 10
    runtimes_v.append(run_benchmark(V, E, 0, 4))

# Calculate k using only the largest graph to minimise process overhead skew
k = runtimes_v[-1] / (V_vals[-1] * (V_vals[-1] * 10))
expected_kVE = [k * v * (v * 10) for v in V_vals]

plt.figure(figsize=(10, 5))
plt.subplot(1, 2, 1)
plt.plot(V_vals, runtimes_v, label='Empirical Runtime', marker='o')
plt.plot(V_vals, expected_kVE, label=f'kVE (k={k:.2e})', linestyle='--')
plt.xlabel('Vertices (V)')
plt.ylabel('Runtime (s)')
plt.title('Runtime vs V (Fixed T=4)')
plt.legend()

# Runtime vs T (Fixed V=1000, E=10000)
T_vals = [1, 2, 4, 6, 8, 12, 16]
runtimes_t = [run_benchmark(1000, 10000, 0, t) for t in T_vals]

plt.subplot(1, 2, 2)
plt.plot(T_vals, runtimes_t, marker='o', color='green')
plt.xlabel('Threads (T)')
plt.ylabel('Runtime (s)')
plt.title('Runtime vs T (Fixed V=1000, E=10000)')

# Watermark
plt.text(
    0.95, 0.95, IIIT_USERNAME,
    ha="right", va="top",
    transform=plt.gca().transAxes,
    fontsize=10, color="gray", alpha=0.7,
)

plt.tight_layout()
plt.savefig('performance_analysis.png')
