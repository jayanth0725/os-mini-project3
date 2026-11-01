## Birthday Boy Performance Analysis

![Performance Analysis Plots](concurrency/birthday-boy/performance_analysis.png)

### Runtime vs T (Fixed Cores: T=4)

The empirical runtime closely aligns with the expected theoretical complexity of $O(VE)$.To map the expected complexity, a hardware-specific constant $k = 2.21 \times 10^{-9}$ was calculated using the runtime of the largest graph ($V=5000$) to minimise the skew from process startup and I/O parsing overhead. To ensure the worst-case scenario was benchmarked, the graphs were generated as reverse linear chains filled with random self-loops, forcing the algorithm to execute all $V-1$ iterations. The resulting $kVE$ curve matches the empirical data, confirming the algorithm's scaling is dominated by the atomic Compare-and-Swap operations in the edge relaxation loop.

### Runtime vs T (Fixed V=1000, E=10000)
The runtime decreases as the workoad is distributed across multiple threads, reaching optimal performance between $T=4$ and $T=6$. Beyond this point, the runtime progressively increases. This occurs because once the thread exceeds the processor's optimal core capacity, the overhead of OS context switching and severe lock contention at the shared *pthread_barrier* outweighs the computational benfits of parallelisation. This strictly bounds the maximum parallel speedup, demonstrating Amdahl's Law in practice.