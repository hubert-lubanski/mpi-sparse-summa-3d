#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <cstdint>
#include <cstring>
#include <utility>
#include <cmath>

#include <sys/mman.h>
#include <sys/stat.h>

#include <vector>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <cstdarg>

#include "common.hpp"
#include "matrix.hpp"

/* Clever way to enable/disable OMP with -fopenmp compiler flag.
   Source: https://stackoverflow.com/a/8390440  */
#ifdef _OPENMP
    NOTE("Compiling with OpenMP.");
   #include <omp.h>
#else
    NOTE("Compiling " BOLD "without" MODE_RESET " OpenMP." );
   #define omp_get_thread_num() 0
#endif

#define TYPE_2D 1
#define TYPE_3D 2
#define TYPE_Balanced 3
#define FORCE_TIME 10

struct input_args {
    bool verbose, count_greater;
    int log_time;
    int type;

    double greater;
    uint64_t layers;

    char *A_file, *B_file;
};



int parse_args(int argc, char **argv, struct input_args *ia) {

    ia->greater = NAN;
    ia->A_file = NULL;
    ia->B_file = NULL;
    ia->verbose = ia->count_greater = false;
    ia->log_time = 0;
    ia->layers = 0;
    ia->type = 0;

    int c;
    while ((c = getopt(argc, argv, "a:b:vg:t:l:T:")) != -1)
    switch (c) {
        case '?':
            switch (optopt) {
                case 'a':
                case 'b':
                case 'g':
                case 't':
                case 'l':
                    log_error("Option -%c requires arguments.\n", optopt);
                    break;
                default:
                    log_error("Unknown option '-%c'.\n", optopt);
                    break;
            }
            return 1;
        
        case 'a':
            ia->A_file = optarg;
            break;
        
        case 'b':
            ia->B_file = optarg;
            break;

        case 'v': ia->verbose = true; break;
        case 'T': 
            ia->log_time = strtol(optarg, NULL, 10);
            break;
        case 'g':
            ia->greater = strtod(optarg, NULL);
            ia->count_greater = true;
            break;
        
        case 'l':
            ia->layers = strtoll(optarg, NULL, 10);
            break;

        case 't':
            switch (optarg[0]) {
                case '2':
                    ia->type = TYPE_2D;
                    break;

                case '3':
                    ia->type = TYPE_3D;
                    break;
                case 'b':
                    ia->type = TYPE_Balanced;
                    break;
                
                default:
                    log_error("Wrong computation type '%s'.\n", optarg);
                    return 1;
            }
            break;
        default:
            log_debug("WHAT?!\n");
            abort();
    }

    bool ret = (ia->A_file == NULL)
            || (ia->B_file == NULL)
            || (ia->type == 0)
            || (ia->type == TYPE_3D && ia->layers == 0);

    log_debug("parse_args returns %d\n", ret);
    return ret;
}

void print_time(double my_time, int level, int rank, int procs, const char *fmt) {
    double max_time, sum_time;

    if (level > 1)
        log_proc(info, rank, "%s %.3fs\n", fmt, my_time);
    
    if (level > 0) {
        MPI_Reduce(&my_time, &max_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
        MPI_Reduce(&my_time, &sum_time, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
        if (rank == 0)
            log_info("%s " BOLD COLORS256(WARN_COLOR) "MAX" MODE_RESET ": %.3fs, " BOLD COLORS256(DEBUG_COLOR)"AVG" MODE_RESET ": %.3fs\n", fmt, max_time, sum_time / procs);
    }

}

void exec_SUMMA2D(int procs, int myRank, struct input_args *ia);
void exec_SUMMA3D(int procs, int myRank, struct input_args *ia);



int main(int argc, char **argv){

    auto start = std::chrono::high_resolution_clock::now();

    check_mpi_error(MPI_Init(NULL, NULL));

    MPI_Comm_set_errhandler(MPI_COMM_WORLD, MPI_ERRORS_RETURN);

    int procs, myRank;
    check_mpi_error(MPI_Comm_size(MPI_COMM_WORLD, &procs));
    check_mpi_error(MPI_Comm_rank(MPI_COMM_WORLD, &myRank));

    #ifdef _OPENMP
        #ifdef MAX_THREADS
            omp_set_num_threads(MAX_THREADS);
        #endif
    int threads = omp_get_max_threads();
    #endif

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    struct input_args ia;
    if (parse_args(argc, argv, &ia) && (myRank == 0)) {
        
        log_error("Invalid input arguments.\n");
        log_error("Input args: verbose := %d\n", ia.verbose);
        log_error("Input args: type    := %d\n", ia.type);
        log_error("Input args: greater := %f\n", ia.greater);
        log_error("Input args: layers  := %lu\n", ia.layers);
        log_error("Input args: log_time:= %u\n", ia.log_time);
        log_error("Input args: A_file  := %s\n", ia.A_file);
        log_error("Input args: B_file  := %s\n", ia.B_file);
        check_mpi_error(MPI_Abort(MPI_COMM_WORLD, 1));
        check_mpi_error(MPI_Finalize());

        return 1;
    }

    check_mpi_error(MPI_Barrier(MPI_COMM_WORLD));    

    
    double time = (((double)duration.count()) / 1000000ul);
    print_time(time, ia.log_time, myRank, procs, "MPI Initialization took:");
    

    double compute_s = MPI_Wtime();

    switch (ia.type)
    {
        case TYPE_2D:
            exec_SUMMA2D(procs, myRank, &ia);
            break;
        case TYPE_3D:
            if (ia.layers == 1)
                exec_SUMMA2D(procs, myRank, &ia);
            else
                exec_SUMMA3D(procs, myRank, &ia);
            break;
        case TYPE_Balanced:
        default:
            if (myRank == 0)
            fprintf(stderr, BOLD COLORS256(WARN_COLOR) "WARN:  " MODE_RESET "Not implemented...\n");
    }

    double compute_e = MPI_Wtime();
    print_time(compute_e - compute_s, ia.log_time, myRank, procs, "Computations took:");

    check_mpi_error(MPI_Barrier(MPI_COMM_WORLD));
    check_mpi_error(MPI_Finalize());
    
}

struct matrix_metadata read_metadata(FILE *mat_file){
    char *metadata = NULL;
    size_t metadata_size = 0;

    struct matrix_metadata md;

    /* Metadata clearly can be contained in RAM */
    getline(&metadata, &metadata_size, mat_file);

    size_t nnz_max_per_row;

    char *ptr = metadata;
    md.rows = strtoul(ptr, &ptr, 10);
    md.cols = strtoul(ptr, &ptr, 10);
    md.nnz_total = strtoul(ptr, &ptr, 10);
    nnz_max_per_row = strtoul(ptr, &ptr, 10);

    free(metadata);

    return md;
}

void  read_parse_csr_data(FILE *mat_file, struct matrix_data *md) {
    // Here mat_file is pointing past the first line
    char *ptr;

    char *data_line = NULL;
    size_t data_line_size = 0;

    char *col_line = NULL;
    size_t col_line_size = 0;
    
    char *row_line = NULL;
    size_t row_line_size = 0;
    

    /* Read and parse values */
    getline(&data_line, &data_line_size, mat_file);
    md->data = (double *)malloc(sizeof(double) * md->nnz_total);

    ptr = data_line;
    for (size_t i = 0; i < md->nnz_total; ++i) {
        md->data[i] = strtod(ptr, &ptr);
    }
    free(data_line);

    /* Read and parse column indecies */
    getline(&col_line, &col_line_size, mat_file);
    md->col_index = (dim_t *)malloc(sizeof(dim_t) * md->nnz_total);

    ptr = col_line;
    for (size_t i = 0; i < md->nnz_total; ++i) {
        md->col_index[i] = strtoul(ptr, &ptr, 10);
    }
    free(col_line);

    /* Read and parse row indecies */
    getline(&row_line, &row_line_size, mat_file);
    md->row_ptr = (size_t *)malloc(sizeof(size_t) * (md->rows + 1));

    ptr = row_line;
    for (size_t i = 0; i < md->rows + 1; ++i) {
        md->row_ptr[i] = strtoul(ptr, &ptr, 10);
    }
    free(row_line);

}




struct matrix_data *distribute_data(struct proc_info *pinfo, const struct matrix_data *md){

    int sproc = pinfo->sproc;

    struct matrix_data *my_md = NULL;

    dim_t __col_ends[sproc + 1];
    all_process_slices(sproc, md->cols, __col_ends);
    const dim_t *col_ends = __col_ends;

    #ifdef ALL_ROWS_PARALLEL
    #pragma omp parallel for
    #endif
    for (dim_t x = 0; x < sproc; ++x){
        const size_t rs = process_slice_start(sproc, x, md->rows);
        const size_t re = process_slice_start(sproc, x + 1, md->rows);

        /* Split V2 */
        dim_t stops[re - rs][sproc + 1];
        memset(stops, 0, sizeof(dim_t) * (re-rs) * (sproc+1));

        size_t nnz_per_proc[sproc];
        memset(nnz_per_proc, 0, sizeof(size_t) * sproc);


        /* Calc process stops in each row */
        #ifndef ALL_ROWS_PARALLEL
        #pragma omp parallel for
        #endif
        for (size_t row = rs; row < re; row++){
            const size_t rel_row = row - rs;

            size_t cp = 1;
            for (size_t idx = md->row_ptr[row]; idx < md->row_ptr[row + 1]; idx++){
                if (md->col_index[idx] <= col_ends[cp - 1])
                    cp = 1;
            
                while (md->col_index[idx] >= col_ends[cp])    
                    cp++;
                

                stops[rel_row][cp] = idx - md->row_ptr[row] + 1;

                #pragma omp atomic update
                nnz_per_proc[cp - 1]++;
            }
        }

        #ifndef ALL_ROWS_PARALLEL
        #pragma omp parallel for
        #endif
        for (size_t r = 0; r < re - rs; ++r){
            dim_t limsup = 0;
            for (size_t p = 1; p < sproc + 1; ++p){
                stops[r][p] = std::max(limsup, stops[r][p]);
                limsup = std::max(limsup, stops[r][p]);
            }
        }

        /* Allocate large enough buffer */
        size_t bufsize = 0;
        int displ[sproc];
        int scnt[sproc];

        for (size_t p = 0; p < sproc; ++p){
            displ[p] = bufsize;
            scnt[p] = get_matrix_data_size(nnz_per_proc[p], re - rs) + sizeof(struct matrix_data);
            bufsize += scnt[p];
        }

        void *sendbuf = malloc(bufsize);

        #ifndef ALL_ROWS_PARALLEL
        #pragma omp parallel for
        #endif
        for (size_t p = 0; p < sproc; ++p){
            size_t data_iter = 0;

            // Setup matrix_data structure
            struct matrix_data *proc_md =
                (struct matrix_data*)(static_cast<char *>(sendbuf) + displ[p]);

            proc_md->nnz_total = nnz_per_proc[p];
            md_set_pointers(proc_md, nnz_per_proc[p]);

            // Combine results from each row
            size_t least_i = 0;
            for (size_t row = rs; row < re; row++){
                size_t rel_row = row - rs;
                proc_md->row_ptr[rel_row] = data_iter;
                size_t base = md->row_ptr[row];


                for (size_t i = base + stops[rel_row][p]; i < base + stops[rel_row][p+1]; ++i){
                    proc_md->data[data_iter] = md->data[i];
                    proc_md->col_index[data_iter] = md->col_index[i] - col_ends[p];

                    data_iter++; 
                }
            }
            proc_md->row_ptr[re - rs] = data_iter;
            proc_md->rows = re - rs;
            proc_md->cols = col_ends[p+1] - col_ends[p];

            
        }

        log_debug("Sending...\n");

        // column coord == 0
        
        
            
        if (x == 0){
            // log_debug("Scattering size among 0-th row\n");
            #pragma omp critical
            {
                check_mpi_error(
                    MPI_Scatter(scnt, 1, MPI_INT, MPI_IN_PLACE, 0, MPI_INT, 0, pinfo->comms[ROW_COMM_IDX])
                );

                // In-place send
                // log_debug("Scattering data among 0-th row\n");
                check_mpi_error(
                    MPI_Scatterv(sendbuf, scnt, displ, MPI_BYTE,
                                MPI_IN_PLACE, scnt[0], MPI_BYTE, 0,
                                pinfo->comms[ROW_COMM_IDX])
                );
            }
            // log_debug("Preparing my data...\n");
            // md_set_pointers(my_md, my_md->nnz_total);
            
            // Realloc the buffer so that it fits nicely
            my_md = (struct matrix_data *)sendbuf;
            size_t size = sizeof(struct matrix_data) + my_md->get_csr_data_size();

            my_md = (struct matrix_data *)realloc(sendbuf, size);
            // Data could change
            md_set_pointers(my_md, my_md->nnz_total);

            // free(sendbuf);
        }
        else {
            log_debug("creating intercomm...\n");
            // Create intercomm to the process row
            MPI_Comm row_intercomm;
            int row_leader_rank;
            const int coords[3] = {0, x, 0};
            check_mpi_error(MPI_Cart_rank(pinfo->grid_comm, coords, &row_leader_rank));

            #pragma omp critical
            {
                check_mpi_error(MPI_Intercomm_create(MPI_COMM_SELF, 0, pinfo->grid_comm, row_leader_rank, 0xca11, &row_intercomm));

                // Scatter data to *different* group
                check_mpi_error(MPI_Scatter(scnt, 1, MPI_INT, NULL, 0, MPI_INT, MPI_ROOT, row_intercomm));
                check_mpi_error(MPI_Scatterv(sendbuf, scnt, displ, MPI_BYTE, NULL, 0, MPI_BYTE, MPI_ROOT, row_intercomm));
            }

            // Free resources
            free(sendbuf);
            check_mpi_error(MPI_Comm_free(&row_intercomm));
        }
    }
    free(md->data);
    free(md->col_index);
    free(md->row_ptr);

    assertfmt(my_md != NULL, "Init's md is not set.");
    return my_md;
}

struct matrix_data *receive_matrix(struct proc_info *pinfo){

    int my_size = 0;
    void *recvbuff = NULL;
    struct matrix_data *ret = NULL;
    if (pinfo->coords[COL_COMM_IDX] == 0) {
        check_mpi_error(
            MPI_Scatter(NULL, 0, MPI_INT, &my_size, 1, MPI_INT, 0, pinfo->comms[ROW_COMM_IDX])
        );

        // log_proc(error, pinfo->myRank, "My size = %d.\n", my_size);

        recvbuff = malloc(my_size);

        // log_proc(debug, pinfo->myRank, "Receiving scattered data on 0-th row\n");
        check_mpi_error(
            MPI_Scatterv(NULL, NULL, NULL, MPI_BYTE,
                     recvbuff, my_size, MPI_BYTE, 0,
                     pinfo->comms[ROW_COMM_IDX])
        );

        // log_proc(debug, pinfo->myRank, "Data received from scatter on 0-th row\n");
        ret = (struct matrix_data *)recvbuff;
        md_set_pointers(ret, ret->nnz_total);
    }
    else {
        MPI_Comm inter;

        check_mpi_error(
            MPI_Intercomm_create(pinfo->comms[ROW_COMM_IDX], 0, pinfo->grid_comm, 0, 0xca11, &inter)
        );

        check_mpi_error(
            MPI_Scatter(NULL, 1, MPI_INT, &my_size, 1, MPI_INT, 0, inter)
        );

        recvbuff = malloc(my_size);

        check_mpi_error(
            MPI_Scatterv(NULL, NULL, NULL, MPI_BYTE, recvbuff, my_size, MPI_BYTE, 0, inter)
        );

        ret = (struct matrix_data *)recvbuff;
        md_set_pointers(ret, ret->nnz_total);

        check_mpi_error(MPI_Comm_free(&inter));
    }

    assert(ret != NULL);
    return ret;

}


struct matrix_data *distribute_matrix(struct proc_info *pinfo, char *matrix_file,
                                      size_t *rptr = NULL, size_t *cptr = NULL){
    
    log_proc(debug, pinfo->myRank, "%s\n", __func__);

    if (pinfo->myRank != 0) {
        return receive_matrix(pinfo);
    }

    struct matrix_data temporary;

    FILE *matf = fopen(matrix_file, "r");

    if (!matf) {
        log_error("Opening of file '%s' failed.\n", matrix_file);
        fclose(matf);
        MPI_Abort(MPI_COMM_WORLD, MPI_ERR_FILE);
    }

    temporary.metadata = read_metadata(matf);
    assert(temporary.rows == temporary.cols);
    if (rptr) *rptr = temporary.rows;
    if (cptr) *cptr = temporary.cols;


    /* We have a gurantee that the WHOLE MATRIX will fit **TWICE** into rank 0
       process memory.
    */
    read_parse_csr_data(matf, &temporary);
    fclose(matf);


    // get_process_slice(pinfo, temporary.rows);
    
    auto ret = distribute_data(pinfo, &temporary);
    return ret;
}


struct matrix_data *distribute_matrix_3d(struct proc_info *pinfo, char *matrix_file, bool row_split = 0){

    log_proc(debug, pinfo->myRank, "%s...\n", __func__);

    struct matrix_data *my_md = NULL;

    if (pinfo->coords[FBR_COMM_IDX] != 0) {
        
        size_t recv[2];
        int my_sendcount = 0;
        check_mpi_error(
            MPI_Bcast(recv, 2, MPI_UNSIGNED_LONG, 0, pinfo->comms[FBR_COMM_IDX])
        );

        const size_t rows = recv[0], cols = recv[1];

        check_mpi_error(
            MPI_Scatter(NULL, 0, MPI_INT,
                        &my_sendcount, 1, MPI_INT,
                        0, pinfo->comms[FBR_COMM_IDX])
        );
        size_t nnz = my_sendcount / (sizeof(double) + sizeof(dim_t));

        size_t split_dim = (row_split ? rows : cols);

        const auto [slice_start, slice_end] = process_slice_range(pinfo->layers, pinfo->comm_ranks[FBR_COMM_IDX], split_dim);
        
        if (row_split)
            my_md = allocate_md_csr(nnz, slice_end - slice_start, cols);
        else
            my_md = allocate_md_csc(nnz, rows, slice_end - slice_start);

        check_mpi_error(
            MPI_Scatterv(NULL, NULL, NULL, MPI_BYTE,
                         my_md->data, my_sendcount, MPI_BYTE,
                         0, pinfo->comms[FBR_COMM_IDX])
        );

        check_mpi_error(
            MPI_Scatterv(NULL, NULL, NULL, MPI_UNSIGNED_LONG,
                         my_md->col_ptr, slice_end - slice_start + 1, MPI_UNSIGNED_LONG,
                         0, pinfo->comms[FBR_COMM_IDX])
        );


        /* Fix col_ptr numbering */
        for (size_t c = 1; c < slice_end - slice_start + 1; c++){
            my_md->col_ptr[c] -= my_md->col_ptr[0];
        }
        my_md->col_ptr[0] = 0;

    }
    else {
        struct matrix_data *my_2d = distribute_matrix(pinfo, matrix_file);
        
        // MPI_Request req;
        size_t _send[2] = {my_2d->rows, my_2d->cols};

        check_mpi_error(
            MPI_Bcast(_send, 2, MPI_UNSIGNED_LONG, 0, pinfo->comms[FBR_COMM_IDX])
        );

        // print_csr_matrix(&my_2d->csr, my_2d->nnz_total, my_2d->rows, my_2d->cols);
        if (!row_split)
            csr_to_csc(&my_2d);
        // print_csc_matrix(&my_2d->csc, my_2d->nnz_total, my_2d->rows, my_2d->cols);

        /* Copy matrix data in layer order */

        int sendcount[pinfo->layers];
        int displs[pinfo->layers];
        size_t bytes = (sizeof(double) + sizeof(dim_t)) * my_2d->nnz_total;

        void *buffer = malloc(bytes);
        void *ptr = buffer;

        size_t split_dim = (row_split ? my_2d->rows : my_2d->cols);
        // data pointer is shared and row/col_index col/row_ptr are unions!

        for (dim_t p = 0; p < pinfo->layers; ++p){
            // Okay C++, this is cool...
            const auto [slice_start, slice_end] = process_slice_range(pinfo->layers, p, split_dim);

            void *ptr_before = ptr;
            const size_t elems = my_2d->col_ptr[slice_end] - my_2d->col_ptr[slice_start];

            std::memcpy(ptr, my_2d->data + my_2d->col_ptr[slice_start], sizeof(double) * elems);
            ptr = static_cast<double *>(ptr) + elems;

            std::memcpy(ptr, my_2d->row_index + my_2d->col_ptr[slice_start], sizeof(dim_t) * elems);
            ptr = static_cast<dim_t *>(ptr) + elems;

            sendcount[p] = static_cast<char *>(ptr) - static_cast<char *>(ptr_before);
            displs[p] = static_cast<char *>(ptr_before) - static_cast<char *>(buffer);
        }

        // log_proc(warn, pinfo->myRank, "Bcast-wait: {rows,cols}\n");
        // check_mpi_error(MPI_Wait(&req, MPI_STATUS_IGNORE));

        /* Send each process their data size ~ nnz */
        if_debug {
            std::stringstream s;
            for (dim_t p = 0; p < pinfo->layers; ++p)
                s << sendcount[p] << " ";
            log_proc(debug, pinfo->myRank, "sendcount: %s\n", s.str().c_str());
        }

        check_mpi_error(
            MPI_Scatter(sendcount, 1, MPI_INT,
                        MPI_IN_PLACE, 1, MPI_INT,
                        0, pinfo->comms[FBR_COMM_IDX])
        );
        /* Alloc our matrix_data */
        size_t nnz = sendcount[0] / (sizeof(double) + sizeof(dim_t));
        const auto [slice_start, slice_end] = process_slice_range(pinfo->layers, pinfo->comm_ranks[FBR_COMM_IDX], split_dim);

        if (row_split)
            my_md = allocate_md_csr(nnz, slice_end - slice_start, my_2d->cols);
        else
            my_md = allocate_md_csc(nnz, my_2d->rows, slice_end - slice_start);

        /* Scatter data among fiber */
        check_mpi_error(
            MPI_Scatterv(buffer, sendcount, displs, MPI_BYTE,
                        my_md->data, sendcount[0], MPI_BYTE,
                        0, pinfo->comms[FBR_COMM_IDX])
        );

        free(buffer);

        /* Calc each process fragment of col_ptr */
        for (dim_t p = 0; p < pinfo->layers; ++p){
            const auto [slice_start, slice_end] = process_slice_range(pinfo->layers, p, split_dim);

            displs[p] = slice_start;
            sendcount[p] = slice_end - slice_start + 1;
        }

        /* Scatter column pointers */
        check_mpi_error(
        MPI_Scatterv(my_2d->col_ptr, sendcount, displs, MPI_UNSIGNED_LONG,
                     my_md->col_ptr, split_dim + 1, MPI_UNSIGNED_LONG,
                     0, pinfo->comms[FBR_COMM_IDX])
        );

        free(my_2d);
    }

    assert(my_md != NULL);
    return my_md;

}


void init_proc_info(struct proc_info *pinfo, size_t procs, rank_t myRank, int layers){

    pinfo->layers = layers;
    int sproc;

    if (layers != 0) {
        assert(procs % layers == 0);
        // IEEE-754 guarantees this is correct, since procs < 2^53
        sproc = (int)(sqrt(procs / layers));  
        assert ((sproc * sproc) == (procs / layers));  
    }
    else {
        sproc = (int)(sqrt(procs));
        assert ((sproc * sproc) == procs);
    }


    pinfo->myRank = myRank;
    pinfo->procs = procs;
    pinfo->sproc = sproc;

    for (size_t i = 0; i < 3; ++i) {
        pinfo->comms[i] = MPI_COMM_NULL;
        pinfo->comm_ranks[i] = 0;
        pinfo->coords[i] = 0;
    }

    pinfo->my_A = pinfo->my_B = NULL;
}


struct proc_info organize_procs(size_t procs, rank_t myRank, int layers) {
    struct proc_info pi;
    init_proc_info(&pi, procs, myRank, layers);


    const int dims[3] = {pi.sproc, pi.sproc, layers};
    const int periods[3] = {0,0,0};

    const int ndims = 2 + (layers > 0);

    check_mpi_error(
        MPI_Cart_create(MPI_COMM_WORLD, ndims, dims, periods, 1, &pi.grid_comm)
    );


    if (pi.grid_comm == MPI_COMM_NULL) {
        log_error_proc(myRank, "No associated cartesian grid\n");
        MPI_Abort(MPI_COMM_WORLD, MPI_ERR_DIMS);
    }

    // Remember the grid rank and coordinates
    check_mpi_error(MPI_Comm_rank(pi.grid_comm, &pi.grid_rank));
    check_mpi_error(
        MPI_Cart_coords(pi.grid_comm, pi.grid_rank, ndims, pi.coords)
    );


    /* Now we split each process into its row/column comms */
    const int row_comm_split[3] = {1, 0, 0}; 
    check_mpi_error(
        MPI_Cart_sub(pi.grid_comm, row_comm_split, &pi.comms[ROW_COMM_IDX])
    );

    check_mpi_error (
        MPI_Comm_rank(pi.comms[ROW_COMM_IDX], &pi.comm_ranks[ROW_COMM_IDX])
    );



    const int col_comm_split[3] = {0, 1, 0};
    check_mpi_error(
        MPI_Cart_sub(pi.grid_comm, col_comm_split, &pi.comms[COL_COMM_IDX])
    );

    check_mpi_error (
        MPI_Comm_rank(pi.comms[COL_COMM_IDX], &pi.comm_ranks[COL_COMM_IDX])
    );

    if (layers > 0) {
        const int dep_comm_split[3] = {0, 0, 1};
        check_mpi_error(
            MPI_Cart_sub(pi.grid_comm, dep_comm_split, &pi.comms[FBR_COMM_IDX])
        );

        check_mpi_error (
            MPI_Comm_rank(pi.comms[FBR_COMM_IDX], &pi.comm_ranks[FBR_COMM_IDX])
        );
    }


    if_debug MPI_Forall(MPI_COMM_WORLD, rank,
        printf("Proc %u -- (%u, %u, %u) | ranks -- (%u, %u, %u)\n", rank,
                pi.coords[0], pi.coords[1], pi.coords[2],
                pi.comm_ranks[0], pi.comm_ranks[1], pi.comm_ranks[2]);
        fflush(stdout);
    );

    
    return pi;
}


static size_t mat_add_counter = 0;

class md_dptr_t {
    public:
    struct matrix_data **ptr;

    md_dptr_t(){ptr = NULL;}

    md_dptr_t(struct matrix_data **mdptr)
    : ptr (mdptr)
    {}

    md_dptr_t &operator+=(const md_dptr_t &other) {
        log_debug("mat_add %zu\n", mat_add_counter++);
        if (ptr == NULL)
            *this = other;
        else if (other.ptr != NULL) {
            mat_add(ptr, other.ptr);
        }
        return *this;
    }
    
    operator struct matrix_data **() const {
        return ptr;
    }
};


void display_results(
    struct proc_info *pinfo,
    struct matrix_data *my_res,
    size_t res_rows, size_t res_cols
){
    size_t my_size = sizeof(struct matrix_data) + my_res->get_csr_data_size();

    size_t max_size = 0;
    log_proc(warn, pinfo->myRank, "my_size = %zu\n", my_size);
    
    check_mpi_error(
        MPI_Reduce(&my_size, &max_size, 1, MPI_UNSIGNED_LONG, MPI_MAX, 0, pinfo->comms[ROW_COMM_IDX])
    );

    if (pinfo->comm_ranks[ROW_COMM_IDX] != 0)
        check_mpi_error(
            MPI_Gatherv(my_res, my_size, MPI_BYTE,
                        NULL, NULL, NULL, MPI_BYTE,
                        0, pinfo->comms[ROW_COMM_IDX])
        );

    if (pinfo->grid_rank == 0){
        printf("%zu %zu\n", res_rows, res_rows);
    }

    if (pinfo->comm_ranks[ROW_COMM_IDX] == 0) {
        void *recvbuf = malloc(pinfo->sproc * max_size);

        assert(recvbuf != NULL);

        int rc[pinfo->sproc];
        int ds[pinfo->sproc];

        for (size_t y = 0; y < pinfo->sproc; y++){
            rc[y] = max_size;
            ds[y] = y * max_size;       
        }
        check_mpi_error(
            MPI_Gatherv(my_res, my_size, MPI_BYTE, recvbuf, rc, ds, MPI_BYTE, 0, pinfo->comms[ROW_COMM_IDX])
        );
        std::stringstream s[my_res->rows];

        for (size_t y = 0; y < pinfo->sproc; y++){
            struct matrix_data *md;
            md = (struct matrix_data *)(static_cast<char*>(recvbuf) + max_size * y);
            md_set_pointers(md, md->nnz_total);

            size_t data_iter = 0;
            for (size_t row = 0; row < md->rows; row++){
                s[row] << std::setprecision(2) << std::setw(3) << std::fixed ;
                for (size_t col = 0; col < md->cols; col++){
                    if (data_iter < md->row_ptr[row + 1] && md->col_index[data_iter] == col) {
                        s[row] << md->data[data_iter] << " ";
                        data_iter++;
                    }
                    else {
                        s[row] << (double)(0.0) << " ";
                    }
                }
            }            
        }
        fflush(stderr);
        MPI_Forall(pinfo->comms[COL_COMM_IDX], rank,
            for (size_t r = 0; r < my_res->rows; r++){
                printf("%s\n", s[r].str().c_str());
            }
            fflush(stdout);
            fflush(stdout);
        );

        free(recvbuf);
    }
}

inline
size_t count_greater(struct matrix_data *res, double g){
    size_t ret = 0;

    #pragma omp parallel for reduction(+:ret)
    for (size_t n = 0; n < res->nnz_total; ++n){
        ret += (res->data[n] > g);
    }

    return ret;    
}

/*
 * Assumption: my_info.my_A is a CSR matrix
 * Assumption: my_info.my_B is a CSC matrix
 */
struct matrix_data *SUMMA2D(struct proc_info my_info, bool transpose = false) {
    /* We exchanged info with the *whole grid* about minimum space needed to
       fit every A', B' fragment. We don't do that per column/row since
       our arithmetic density is low enough that we simply cannot afford such
       latency hit. And RAM is cheap. */

    size_t max_bytes_A =
        get_matrix_data_size(my_info.my_A->nnz_total, my_info.my_A->rows);

    size_t max_bytes_B =
        get_matrix_data_size(my_info.my_B->nnz_total, my_info.my_B->cols);

    check_mpi_error(
        MPI_Allreduce(MPI_IN_PLACE, &max_bytes_A, 1, MPI_UNSIGNED_LONG, MPI_MAX, my_info.grid_comm)
    );
    check_mpi_error(
        MPI_Allreduce(MPI_IN_PLACE, &max_bytes_B, 1, MPI_UNSIGNED_LONG, MPI_MAX, my_info.grid_comm)
    );


    const size_t A_size = sizeof(struct matrix_data) + max_bytes_A;
    const size_t B_size = sizeof(struct matrix_data) + max_bytes_B;

    struct matrix_data *A_recv, *B_recv;

    A_recv = (struct matrix_data *)malloc(A_size);
    B_recv = (struct matrix_data *)malloc(B_size);

    struct matrix_data *C[my_info.sproc];


    if_debug {
        MPI_Barrier(my_info.grid_comm);
        if (my_info.myRank == 0)
            log_warn("Computation start!\n");
        MPI_Barrier(my_info.grid_comm);    
    }

    /* Main algorithm */
    for (size_t s = 0; s < my_info.sproc; ++s) {

        // Row broadcast
        if (my_info.comm_ranks[ROW_COMM_IDX] == s) { // P(s,j)
            std::memcpy(A_recv, my_info.my_A, my_info.my_A->get_csr_data_size() + sizeof(struct matrix_data));
            check_mpi_error(
                MPI_Bcast(A_recv, A_size, MPI_BYTE, s, my_info.comms[ROW_COMM_IDX])
            );
            
        }
        else {
            check_mpi_error(
                MPI_Bcast(A_recv, A_size, MPI_BYTE, s, my_info.comms[ROW_COMM_IDX])
            );
            md_set_pointers(A_recv, A_recv->nnz_total);
        }

        if (my_info.comm_ranks[COL_COMM_IDX] == s) { // P(i,s)
            std::memcpy(B_recv, my_info.my_B, my_info.my_B->get_csc_data_size() + sizeof(struct matrix_data));
            check_mpi_error(
                MPI_Bcast(B_recv, B_size, MPI_BYTE, s, my_info.comms[COL_COMM_IDX])
            );
        }
        else {
            check_mpi_error(
                MPI_Bcast(B_recv, B_size, MPI_BYTE, s, my_info.comms[COL_COMM_IDX])
            );
            md_set_pointers(B_recv, B_recv->nnz_total);
        }

        C[s] = mat_mult(A_recv, B_recv);
    }

    free(A_recv);
    free(B_recv);
    
    md_dptr_t res = &C[0];
    
    #pragma omp declare reduction(matAdd : md_dptr_t : omp_out += omp_in)
    #pragma omp parallel for reduction(matAdd : res)
    for (size_t s = 1; s < my_info.sproc; ++s){
        res += (C + s);
    }
    
    // Free other partial results
    for (size_t s = 1; s < my_info.sproc; ++s)
        free(C[s]);

    return C[0];
}

void exec_SUMMA2D(int procs, rank_t myRank, struct input_args *ia){

    /* Process zero reads and spreads the matrix among processes */
    size_t _rows, _cols;
    struct proc_info my_info = organize_procs(procs, myRank, 0);

    
    double starttime, endtime;
    starttime = MPI_Wtime();
    my_info.my_A = distribute_matrix(&my_info, ia->A_file, &_rows, &_cols);
    my_info.my_B = distribute_matrix(&my_info, ia->B_file);
    endtime = MPI_Wtime();
    print_time(endtime-starttime, ia->log_time, myRank, procs, "2D data distribution took:");
    
    csr_to_csc(&my_info.my_B);

    starttime = MPI_Wtime();
    struct matrix_data *result = SUMMA2D(my_info);
    endtime = MPI_Wtime();
    print_time(endtime-starttime, ia->log_time, myRank, procs, "SUMMA2D took:");
    

    if (ia->count_greater) {
        size_t my_count = count_greater(result, ia->greater);
        size_t all_count = 0;
        check_mpi_error(
            MPI_Reduce(&my_count, &all_count, 1, MPI_UNSIGNED_LONG, MPI_SUM, 0, MPI_COMM_WORLD)
        );

        if (my_info.myRank == 0)
            printf("%zu\n", all_count);
    }

    if (ia->verbose)
        display_results(&my_info, result, _rows, _cols);

    // Free final result
    free(result);

    free_proc_info(&my_info);
}


struct matrix_data *collSplit(struct proc_info *pinfo, struct matrix_data **md,
bool csr_repr = true){

    if (csr_repr) {
        csr_to_csc(md);
    }

    struct matrix_data *mat = *md;


    // Mat is in CSC now
    const size_t rows = mat->rows, cols = mat->cols, nnz = mat->nnz_total;
    const int layers = pinfo->layers;

    const rank_t fbr_rank = pinfo->comm_ranks[FBR_COMM_IDX];
    MPI_Comm fiber_comm = pinfo->comms[FBR_COMM_IDX];
    

    const auto [ls, le] = process_slice_range(layers, fbr_rank, cols);
    const size_t my_range = le - ls;


    int sendcount[layers];
    int offsets[layers + 1];
    int elements[layers];

    const size_t entry_ratio = (sizeof(double) + sizeof(dim_t));

    offsets[0] = 0;
    for (dim_t p = 0; p < layers; ++p){
        const auto [slice_start, slice_end] = process_slice_range(layers, p, cols);
        elements[p] = mat->col_ptr[slice_end] - mat->col_ptr[slice_start];
    }

    // Exchange nnz per layer
    check_mpi_error(
        MPI_Alltoall(MPI_IN_PLACE, 0, MPI_DATATYPE_NULL,
                    elements, 1, MPI_INT,
                    fiber_comm)
    );

    // Calculate needed space for every outgoing/incoming matrix
    size_t bufsize = 0;
    for (size_t l = 0; l < layers; ++l){
        const auto [slice_start, slice_end] = process_slice_range(layers, l, cols);
        const size_t col_range = slice_end - slice_start;
        const size_t elems = mat->col_ptr[slice_end] - mat->col_ptr[slice_start];

        const size_t send_bytes = elems * entry_ratio + (col_range + 1) * sizeof(size_t);
        const size_t recv_bytes = elements[l] * entry_ratio + (my_range + 1) * sizeof(size_t);

        bufsize += std::max(send_bytes, recv_bytes);
        sendcount[l] = std::max(send_bytes, recv_bytes);
        offsets[l+1] = offsets[l] + sendcount[l];
    }

    /* Allocate and load buffer */
    void *buffer = malloc(bufsize);

    #pragma omp parallel for
    for (dim_t l = 0; l < layers; ++l){
        const auto [slice_start, slice_end] = process_slice_range(layers, l, cols);
        const size_t col_range = slice_end - slice_start;
        const size_t elems = mat->col_ptr[slice_end] - mat->col_ptr[slice_start];

        void *ptr = static_cast<char *>(buffer) + offsets[l];
        
        /* Load data */
        std::memcpy(ptr, mat->data + mat->col_ptr[slice_start], sizeof(double) * elems);
        ptr = static_cast<double *>(ptr) + elems;

        /* Load row indecies */
        std::memcpy(ptr, mat->row_index + mat->col_ptr[slice_start], sizeof(dim_t) * elems);
        ptr = static_cast<dim_t *>(ptr) + elems;
        
        /* Load col pointers (not corrected) */
        std::memcpy(ptr, mat->col_ptr + slice_start, sizeof(size_t) * (col_range + 1));
    }


    /* Exchange data *in-place* */
    check_mpi_error(
        MPI_Alltoallv(MPI_IN_PLACE, NULL, NULL, MPI_DATATYPE_NULL,
                      buffer, sendcount, offsets, MPI_BYTE,
                      fiber_comm)
    );

    
    /* Create dummy matrices */
    struct matrix_data *dummy[layers];
    md_dptr_t arr[layers];
   
    /* Each entry in buffer is a proper CSC matrix data, up to col_ptr
       We correct the col_ptr and transpose matrix into CSR representation,
       since mat_add is written for CSR matrices and doesn't want to
       cooperate with CSC formats.
       CSR -> CSC^T is just swap of values (rows, cols)
    */

    #pragma omp parallel for
    for (size_t l = 0; l < layers; ++l){
        dummy[l] = (struct matrix_data *)malloc(sizeof (struct matrix_data));
        dummy[l]->rows = rows;
        dummy[l]->cols = my_range;
        dummy[l]->nnz_total = elements[l];
        dummy[l]->data = (double *)((char *)buffer + offsets[l]);
        dummy[l]->row_index = (dim_t *)(dummy[l]->data + elements[l]);
        dummy[l]->col_ptr = (size_t *)(dummy[l]->row_index + elements[l]);

        for (size_t i = 1; i < my_range + 1; ++i){
            dummy[l]->col_ptr[i] -= dummy[l]->col_ptr[0];
        }
        dummy[l]->col_ptr[0] = 0;

        /* Look way more sophisitcated that it really is */
        
        transpose_change_repr(dummy[l]);

        arr[l] = (dummy + l);
    }

    md_dptr_t res = &dummy[0];

    #pragma omp declare reduction(matAdd : md_dptr_t : omp_out += omp_in)
    #pragma omp parallel for reduction(matAdd : res)
    for (size_t l = 1; l < layers; ++l){
        res += arr[l];
    }

    // Comeback to original representation in CSC
    
    transpose_change_repr(dummy[0]);

    for (size_t l = 1; l < layers; ++l){
        free(dummy[l]);
    }

    free(buffer);


    return dummy[0];

}

void exec_SUMMA3D(int procs, rank_t myRank, struct input_args *ia){
    struct proc_info my_info = organize_procs(procs, myRank, ia->layers);

    
    double starttime, endtime;
    starttime = MPI_Wtime();
    my_info.my_A = distribute_matrix_3d(&my_info, ia->A_file);
    my_info.my_B = distribute_matrix_3d(&my_info, ia->B_file, true);
    endtime = MPI_Wtime();
    print_time(endtime-starttime, ia->log_time, myRank, procs, "3D data distribution took:");
    



    /* For distribution purpose A is in CSC and B in CSR form.
       However, since the CSC representation of A is also
       a CSR representation of A^T. We simply need to call
       mat_mult(B, A) instead of mat_mult(A, B)
       and interpret the result as CSC matrix
    */

    // TODO("Re-write SUMMA2D to handle tranposed situation!");

    transpose_change_repr(my_info.my_A);    
    csr_to_csc(&my_info.my_A);
    transpose_change_repr(my_info.my_A);    

    csr_to_csc(&my_info.my_B);


    
    starttime = MPI_Wtime();
    struct matrix_data *D = SUMMA2D(my_info); 
    endtime = MPI_Wtime();
    print_time(endtime-starttime, ia->log_time, myRank, procs, "SUMMA2D took:");
     
    
    if_debug MPI_Forall(my_info.grid_comm, rank, 
        printf("Process %u's D matrix fragm:\n", rank);
        print_csr_matrix(&D->csr, D->nnz_total, D->rows, D->cols);  
        
        fflush(stdout);
    );

    
    
    starttime = MPI_Wtime();
    struct matrix_data *C = collSplit(&my_info, &D);
    endtime = MPI_Wtime();
    print_time(endtime-starttime, ia->log_time, myRank, procs, "CollSplit + AlltoAll + Merge took:");
    
    free(D);

    if_debug MPI_Forall(my_info.grid_comm, rank, 
        printf("Process %u's C matrix fragm:\n", rank);
        print_csc_matrix(&C->csc, C->nnz_total, C->rows, C->cols);  
        
        fflush(stdout);
    );

    if ((ia->count_greater)) {
        size_t my_count = count_greater(C, ia->greater);
        size_t all_count;
        check_mpi_error(
            MPI_Reduce(&my_count, &all_count, 1, MPI_UNSIGNED_LONG, MPI_SUM, 0, MPI_COMM_WORLD)
        );

        if (my_info.myRank == 0)
            printf("%zu\n", all_count);
    }

}