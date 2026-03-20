# Extreme-Scale Sparse Matrix Multiplication (SUMMA 2D/3D)
**Distributed HPC Algorithm Implementation via MPI and OpenMP Hybrid Parallelism**

This repository contains an implementation of the SUMMA2D and SUMMA3D (Scalable Universal Matrix Multiplication Algorithm) communication-avoiding algorithms for highly sparse matrices (CSR/CSC formats). Developed and benchmarked on the Okeanos Cray supercomputer cluster (E5-2690 v3 CPUs, distributed NUMA architecture).

## Architectural Highlights
This project was engineered to solve memory-constrained matrix-matrix multiplications by leveraging hybrid parallelism and optimizing underlying hardware network topologies.

* **Hybrid MPI/OpenMP Parallelism:** Combines distributed-memory message passing (MPI) across cluster nodes with shared-memory thread parallelism (OpenMP) within single NUMA nodes. Custom OpenMP reduction pragmas are implemented to accelerate the aggregation of partial matrix dot-products without saturating the network.
* **Network Topology Optimization:** Minimizes main-switch saturation by creating dedicated MPI Intercommunicators to scatter data specifically to active computing rows and columns.
* **In-Place Reductions & Zero-Copy Communications:** Severely limits memory footprint scaling by utilizing `MPI_IN_PLACE` paradigms for `MPI_Alltoallv` and `MPI_Scatterv` operations, performing data exchanges directly within pre-allocated global buffers.
* **Cache-Locality Transformations:** Maximizes CPU L1/L2 cache hit ratios during local matrix multiplications by dynamically transposing and transforming the $B$ matrix from Compressed Sparse Row (CSR) into Compressed Sparse Column (CSC) format, allowing for linear contiguous memory reads during dot-products.

## Technical Debt & Post-Mortem Analysis
Deployed under tight scheduling constraints, the current implementation reveals crucial bottlenecks in memory management and extreme-scale load balancing:

* **Stack Exhaustion via Variable Length Arrays (VLAs):** Relying on initial problem constraints that guaranteed manageable local matrix dimensions, the implementation utilizes C-style VLAs on the stack for certain pointer arrays (e.g., `size_t rrow_ptr[rows + 1]`). While functional within the constrained test cases, this is a critical architectural flaw for production HPC. At extreme scales, this approach bypasses heap allocation and directly risks overflowing the OS thread stack limits (especially restricted in OpenMP worker threads, often capped at 2MB-4MB), resulting in hard `SIGSEGV` faults. A production-grade iteration would strictly mandate heap-based or arena allocations for all dimension-dependent structures.
* **Allocator Lock Contention:** The hybridization of C-style memory management (`malloc`/`free`) with `std::vector` inside the `mat_add` function leads to severe performance degradation under high thread counts. Executing dynamic vector allocations inside an OpenMP reduction loop triggers massive global lock contention within the glibc memory allocator.
* **Unbalanced SUMMA3D Scaling (Straggler Problem):** The SUMMA3D implementation currently lacks the heuristic 3D load-balancing phase. In extreme-scale executions with skewed matrix sparsity patterns, this results in significant tail-latencies, where the entire supercomputer is bottlenecked waiting for heavily loaded outlier nodes to complete computations.
* **MPI 32-bit Integer Overflow Hazard:** Buffer size calculations for `MPI_Scatterv` operations currently map 64-bit `size_t` results into standard 32-bit signed `int` arrays. On massive datasets, this risks silent integer overflows crossing the 2.14 GB threshold, leading to memory corruption and library-level segmentation faults during data distribution.

## Tech Stack
* **Language:** C++20 (Hybrid C/C++ memory models)
* **Frameworks:** OpenMPI / CRAY MPI, OpenMP
* **Core Domains:** High-Performance Computing (HPC), Non-Uniform Memory Access (NUMA), Sparse Matrix Representations (CSR/CSC), Cluster Networking.
