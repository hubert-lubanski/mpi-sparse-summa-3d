#ifndef __MATRIX_HPC
#define __MATRIX_HPC

#include <cstdlib>
#include <cstdint>
#include <cstdio>

typedef int dim_t;

struct matrix_csr {
    double *data;
    dim_t  *col_index;
    size_t *row_ptr;
};

struct matrix_csc {
    double *data;
    dim_t  *row_index;
    size_t *col_ptr;
};

struct matrix_metadata {
    size_t rows, cols;
    size_t nnz_total;
    // size_t nnz_max_per_row;
};

static inline
size_t get_matrix_data_size(size_t nnz, size_t rows_cols) {
    return  (sizeof(double) * sizeof(dim_t)) * nnz
            + sizeof(size_t) * (rows_cols + 1);
}

struct matrix_data {
    // Sweet trick for fast field setting and accessing without unnecessary dots
    union {
        struct matrix_metadata metadata;
        struct {
            size_t rows, cols;
            size_t nnz_total;
        };
    };

    union {
        struct matrix_csr csr;
        struct matrix_csc csc;

        struct {
            double *data;
            union {
                struct {
                    dim_t  *col_index;
                    size_t *row_ptr;
                };
                struct {
                    dim_t  *row_index;
                    size_t *col_ptr;
                };
            };
        };
    };

    

    size_t get_csr_data_size(void) {
        return get_matrix_data_size(nnz_total, rows);
    }

    size_t get_csc_data_size(void) {
        return get_matrix_data_size(nnz_total, cols);
    }

};


static inline
void md_set_pointers(struct matrix_data *md, size_t nnz){
    md->data = (double *)(md + 1);
    md->col_index = (dim_t *)(md->data + nnz);
    md->row_ptr = (size_t *)(md->col_index + nnz);
}

static inline
struct matrix_data *allocate_md_csr(size_t nnz, size_t rows, size_t cols) {
    size_t size = get_matrix_data_size(nnz, rows) + sizeof(struct matrix_data);
    struct matrix_data *md = (struct matrix_data *)malloc(size);
    md->nnz_total = nnz;
    md->rows = rows;
    md->cols = cols;
    md_set_pointers(md, nnz);
    return md;
}

static inline
struct matrix_data *allocate_md_csc(size_t nnz, size_t rows, size_t cols) {
    size_t size = get_matrix_data_size(nnz, cols) + sizeof(struct matrix_data);
    struct matrix_data *md = (struct matrix_data *)malloc(size);
    md->nnz_total = nnz;
    md->rows = rows;
    md->cols = cols;
    md_set_pointers(md, nnz);
    return md;
}

static inline
void print_csr_matrix(const struct matrix_csr *csr, size_t elements, size_t rows, size_t cols){
    // printf("CSR matrix: nnz = %zu, rows = %zu\n", elements, rows);
    size_t data_iter = 0;
    for (size_t r = 0; r < rows; ++r) {
        putchar('|');
        for (size_t c = 0; c < cols; ++c) {
            if (data_iter < csr->row_ptr[r+1] && csr->col_index[data_iter] == c) {
                printf("%2.3g", csr->data[data_iter]);
                data_iter++;
            }
            else {
                printf("%2.3g", 0.0);
            }
            if (c != cols - 1)
                putchar(' ');
        }
        putchar('|');
        putchar('\n');
    }
    putchar('\n');
}

static inline
void print_csc_matrix(const struct matrix_csc *csc, size_t elements, size_t rows, size_t cols){
    size_t data_iter = 0;
    for (size_t r = 0; r < rows; r++){
        putchar('|');
        // O(nnz^2) but whatever...
        for (size_t c = 0; c < cols; c++){
            size_t idx = csc->col_ptr[c];
            while (idx < csc->col_ptr[c + 1] && csc->row_index[idx] < r)
                idx++;

            if (idx < csc->col_ptr[c + 1] && csc->row_index[idx] == r) {
                printf("%2.3g", csc->data[idx]);
            }
            else
                printf("%2.3g", 0.0);
            if (c != cols - 1)
                putchar(' ');
        }

        putchar('|');
        putchar('\n');
    }
    putchar('\n');
}

static inline
void print_raw_csr_data(const struct matrix_data *mat){
    printf("rows = %zu, cols = %zu, nnz = %zu\n", mat->rows, mat->cols, mat->nnz_total);
    printf("values:   | ");
    for (size_t n = 0; n < mat->nnz_total; ++n){
        printf("%2.3g, ", mat->data[n]);
    }
    printf("|\nindecies: | ");
    for (size_t n = 0; n < mat->nnz_total; ++n){
        printf("%2u, ", mat->col_index[n]);
    }
    printf("|\npointers: | ");
    for (size_t n = 0; n < mat->cols; ++n){
        printf("%2zu, ", mat->row_ptr[n]);
    }
    printf("|\n");
}

static inline
void print_raw_csc_data(const struct matrix_data *mat){
    printf("rows = %zu, cols = %zu, nnz = %zu\n", mat->rows, mat->cols, mat->nnz_total);
    printf("values: | ");
    for (size_t n = 0; n < mat->nnz_total; ++n){
        printf("%2.3g, ", mat->data[n]);
    }
    printf("|\nindecies: | ");
    for (size_t n = 0; n < mat->nnz_total; ++n){
        printf("%2u, ", mat->row_index[n]);
    }
    printf("|\npointers: | ");
    for (size_t n = 0; n < mat->rows; ++n){
        printf("%2zu, ", mat->col_ptr[n]);
    }
    printf("|\n");
}

static inline
void transpose_change_repr(struct matrix_data *mat) {
    size_t t = mat->cols;
    mat->cols = mat->rows;
    mat->rows = t;
}


void csr_to_csc(struct matrix_data **md);
struct matrix_data *mat_mult(struct matrix_data *A_data, struct matrix_data *B_data, bool transposed = false);
void mat_add(struct matrix_data **A_data, struct matrix_data **B_data, bool transposed = false);

#endif /* __MATRIX_HPC */