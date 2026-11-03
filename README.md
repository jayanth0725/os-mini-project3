# Mini Project 3

---

Mini-project 3 from CS3.301 Operating Systems and Networks, Monsoon 2026

## concurrency

---

### Build

```bash
cd concurrency
make all            # builds airport-troubles/airport-troubles and birthday-boy/birthday-boy
make clean
```

### Airport Troubles

#### Run

```bash
cd airport-troubles
./airport-troubles
```

#### Input format

First line: a single integer `N` containing the number of lines that will be entered next.

Next `N` lines: three space-separated values each, `<time> <actor> <id>`.

`<actor>` can be one of `Student` or `Immigration officer`. `Baggage handler` isn't part of the input since their action times are dependent on the stamp receipt times.


#### Assumptions

None made

#### Known bugs

None known


### Birthday Boy


#### Run

```bash
cd birthday-boy
./birthday-boy
```

#### Input format

First line: space-separated integers `V E N T` which are the number of vertices, number of edges, the source node and the number of threads which will be spawned, respectively.

Then follow `E` lines with two space-separated integers each: `S D` which are the endpoints of the edge. `S` and `D` are zero-indexed identifiers for the vertices. Edges are bidirectional.

#### Assumptions

- Graph Properties: All edges provided in the input are strictly bidirectional and unweighted, implicitly treated as having a distance weight of 1.

- Infinity Value: The value *1e9* safely represents "infinity" for initial vertex distances and will not overflow standard integer limits during $+1$ edge relaxations.

- Benchmarking: For the performance analysis, generating a reverse linear graph structure padded with self-loops accurately forces the worst-case execution time by guaranteeing exactly one distance update per Bellman-Ford iteration.

#### Known bugs

None known

#### Performance Analysis

![Performance Analysis Plots](concurrency/birthday-boy/performance_analysis.png)

##### Runtime vs V (Fixed Cores: T=4)

The empirical runtime closely aligns with the expected theoretical complexity of $O(VE)$. To map the expected complexity, a hardware-specific constant $k = 2.29 \times 10^{-9}$ was calculated using the runtime of the largest graph ($V=5000$) to minimise the skew from process startup and I/O parsing overhead. To ensure the worst-case scenario was benchmarked, the graphs were generated as reverse linear chains filled with random self-loops, forcing the algorithm to execute all $V-1$ iterations. The resulting $kVE$ curve matches the empirical data, confirming the algorithm's scaling is dominated by the atomic Compare-and-Swap operations in the edge relaxation loop.

##### Runtime vs T (Fixed V=1000, E=10000)
The runtime decreases as the workload is distributed across multiple threads, reaching optimal performance between $T=4$ and $T=6$. Beyond this point, the runtime progressively increases. This occurs because once the thread count exceeds the processor's optimal core capacity, the overhead of OS context switching and severe lock contention at the shared custom mutex and condition variable barrier outweighs the computational benefits of parallelisation. Because this user-space barrier relies on explicit mutex acquisitions and condition variable broadcasts, it introduces higher locking overhead, which explains why performance degrades more sharply at higher thread counts. This strictly bounds the maximum parallel speedup, demonstrating Amdahl's Law in practice.

## xv6

---

### Build

```bash
cd xv6
make qemu       # boot xv6; Ctrl-A X to quit
make clean
```

### Run

```bash
# in the xv6 shell
symlinktest
usertests -q

# or from the outside
./test-xv6.py symlinktest
./test-xv6.py -q usertests
```

### Symbolic Links

#### Example Usage

##### `ln` user program

```bash
ln -s README.md README # Creates a soft link called README pointing to README.md
```

```bash
ln README.md README # Creates a hard link called README pointing to README.md
```

##### `readlink` user program

```bash
$ readlink README
README.md
```

```bash
$ readlink README.md
# Prints an error message
```

#### Assumptions

None made

#### Known bugs

None known
