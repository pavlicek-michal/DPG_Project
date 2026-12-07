# Fast Insertion-Based BVH Optimization

C++ implementation of **Fast Insertion-Based Optimization of Bounding Volume Hierarchies** (Bittner, Hapala, Havran, 2013) built within the `nanoGOLEM` ray tracing framework for the A4M39DPG course at CTU FEL, Prague.

**Technical Report:** [Fast Insertion-Based Optimization of BVHs (PDF)](https://michal-pavlicek.cz/reports/bvh-optimization.pdf)

<!-- Optional: drop in Figure 3 (test scenes) and Figure 4 (SAH convergence) from the report -->
<!-- | Test Scenes | SAH Convergence (Sibenik & Powerplant) |
| :---: | :---: |
| ![Test Scenes](docs/scenes.png) | ![SAH Convergence](docs/sah_convergence.png) | -->

---

## Algorithm & Engineering Highlights

Starting from a top-down spatial median split BVH (1 primitive per leaf), the optimizer iteratively restructures the hierarchy to minimize the Surface Area Heuristic (SAH):

- **Candidate Selection (`M_COMB`):** Prioritizes expensive nodes based on surface area, child imbalance, and empty space (`M_AREA * M_MIN * M_SUM`), falling back to random selection once a patience threshold is reached.
- **Branch-and-Bound Reinsertion:** Removes candidate nodes, repairs the tree, and uses branch-and-bound search to find the optimal reinsertion point before refitting AABBs up to the root.
- **Profiling-Driven Optimizations (Xcode Instruments):**
  - Replaced full-tree SAH recomputation with **incremental SAH updates** during AABB refitting.
  - Introduced a **persistent min-heap** in `BranchAndBound` to eliminate per-call heap allocations.
  - Added **centroid-based child sorting** along the longest split axis so front-to-back ray traversal visits the near child first.

---

## Benchmarks

Measured single-threaded on an Apple MacBook Pro (M1 Pro, 32 GB RAM, Apple Clang 17, `-O3`) across 10 scenes up to **12.7M triangles** (`c_T = 3, c_I = 2, k = 0.01`):

| Scene | Triangles | SAH Reduction | RT Time Reduction | Perf (Mrays/s) |
| :--- | :---: | :---: | :---: | :---: |
| **Sponza** *(arch.)* | 262k | **-55.7%** | **-59.1%** | 0.50 → 1.23 |
| **Powerplant** *(arch.)* | 12.76M | **-51.8%** | **-48.4%** | 1.00 → 1.94 |
| **Conference** *(arch.)* | 283k | **-51.6%** | **-47.9%** | 0.90 → 1.73 |
| **Sibenik** *(arch.)* | 80k | **-47.0%** | **-34.1%** | 0.70 → 1.07 |
| **City** *(arch.)* | 68k | **-37.6%** | **-30.0%** | 3.20 → 4.57 |
| **A10** *(object)* | 219k | -39.1% | -25.0% | 5.33 → 7.11 |
| **Hairball** *(object)* | 2.88M | -13.8% | -9.2% | 0.84 → 0.93 |

**Takeaway:** Insertion-based optimization delivers major speedups (**30–59%**) on architectural scenes with large amounts of empty space, while dense individual objects (e.g., Armadillo, Asian Dragon) see minimal gains—confirming the findings of the original paper.

---

## Key Files

Because `nanoGOLEM` is a larger university framework, the core optimization code lives in:
- [`src/insertionbvh.cpp`](src/insertionbvh.cpp) — Insertion-based BVH optimizer (`M_COMB` selection, branch-and-bound reinsertion, incremental SAH, centroid sorting)
- [`src/insertionbvh.h`](src/insertionbvh.h) — Optimizer interface and persistent min-heap structures
- [`src/tdbvh.cpp`](src/tdbvh.cpp) — Spatial median split baseline and `SBVHNode` parent pointer extension

---

## Build & Run

```bash
cd src
make