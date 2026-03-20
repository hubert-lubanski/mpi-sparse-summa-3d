#ifndef MPI_COMMON_H
#define MPI_COMMON_H

#define MAKELOGS

#include "logger.h"
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <mpi.h>

#include "matrix.hpp"

#define check_mpi_error(n) __check_mpi_error(__FILE__, __LINE__, n)

static inline void __check_mpi_error(const char *file, const int line, const int n)
{
    unlikely_if (n != MPI_SUCCESS)
    {
        char errbuffer[MPI_MAX_ERROR_STRING];
        int errlen;
        int rank;
        MPI_Comm_rank(MPI_COMM_WORLD, &rank);
        MPI_Error_string(n, errbuffer, &errlen);
        log_error("********************\n");
        log_error("Process %d raised MPI-error!\n", rank);
        log_error("%s\n", errbuffer);
        log_error("Location: %s:%i\n", file, line);
        log_error("********************\n");
        log_info("Stopping MPI job...\n");
        MPI_Abort(MPI_COMM_WORLD, n);
    }
}

#define _resolve(x) x
#define log_proc(X, rank, fmt, ...)   _resolve(log_ ## X("[%u]: " fmt, rank, ##__VA_ARGS__))

#define log_error_proc(rank, fmt, ...) log_error("[%d]: " fmt, rank, ##__VA_ARGS__)
#define log_reach_proc(rank)    \
    __logfmtfd_out(LOGFD, BOLD COLORS256(REACH_COLOR)"P%d reached " MODE_RESET __FILE__ " (%d).\n" , rank, __LINE__)

#define MPI_Forall(comm, __rank, body)                      \
    do {                                                    \
        int __rank, __procs;                                \
        MPI_Comm_rank(comm, &__rank);                       \
        MPI_Comm_size(comm, &__procs);                      \
                                                            \
        MPI_Barrier(comm);                                  \
        for (int __p = 0; __p < __procs; ++__p) {           \
            MPI_Barrier(comm);                              \
            if (__p == __rank) {                            \
                body;                                       \
            }                                               \
        }                                                   \
    } while(0)




typedef int rank_t;


#define ROW_COMM_IDX 0
#define COL_COMM_IDX 1
#define FBR_COMM_IDX 2

struct proc_info {
    /* Global info */
    size_t procs;
    rank_t myRank;
    int sproc;
    int layers;

    /* Grid info and Comms */
    MPI_Comm grid_comm;
    rank_t grid_rank;
    dim_t coords[3]; // x, y, z

    MPI_Comm comms[3];  // Row, Col, Depth
    rank_t comm_ranks[3];

    
    struct matrix_data *my_A, *my_B;
};


static inline
void free_proc_info(struct proc_info *pinfo) {
    MPI_Comm_free(&pinfo->grid_comm);
    for (size_t i = 0; i < 3; ++i)
        MPI_Comm_free(pinfo->comms + i);


    free(pinfo->my_A);
    free(pinfo->my_B);
}


static inline
size_t process_slice_start(size_t slices, rank_t sliceRank, size_t N){
    const size_t div = N / slices;
    const size_t left = N - (div * slices);

    const size_t start = div * sliceRank + ((sliceRank < left) ? sliceRank : left);
    return start;
}

static inline
std::pair<size_t, size_t> process_slice_range(size_t slices, rank_t sliceRank, size_t N){
    const size_t a = process_slice_start(slices, sliceRank, N);
    const size_t b = process_slice_start(slices, sliceRank + 1, N);

    return {a,b};
}

static inline
void all_process_slices(dim_t slices, dim_t N, dim_t *arr){
    const dim_t div = N / slices;
    const dim_t left = N - (div * slices);

    for (dim_t i = 0; i < slices + 1; ++i)
        arr[i] = div * i + ((i < left) ? i : left);
}


#endif /* MPI_COMMON_H */