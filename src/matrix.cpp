#include "matrix.hpp"

#include "common.hpp"
#include <cstring>
#include <vector>
#include <cstdint>


void csr_to_csc(struct matrix_data **md){

    log_debug("%s\n", __func__);

    size_t rows = (*md)->rows;
    size_t cols = (*md)->cols;
    size_t nnz  = (*md)->nnz_total;
    struct matrix_csr *csr = &(*md)->csr;

    struct matrix_data *tmp = allocate_md_csc(nnz, rows, cols);
    memset(tmp->data, 0, get_matrix_data_size(nnz, cols));

    /* Count number of non-zeros per column */
    for (size_t n = 0; n < nnz; n++){
        tmp->col_ptr[csr->col_index[n]]++;
    }

    /* Cumulative sum of above */
    for (size_t c = 0, sum = 0; c < cols; c++){
        size_t t = tmp->col_ptr[c];
        tmp->col_ptr[c] = sum;
        sum += t;
    }
    tmp->col_ptr[cols] = nnz;

    for (size_t r = 0; r < rows; r++) {
        for (size_t idx = csr->row_ptr[r]; idx < csr->row_ptr[r+1]; idx++){
            size_t col = csr->col_index[idx];
            size_t dest = tmp->col_ptr[col];

            tmp->row_index[dest] = r;
            tmp->data[dest] = csr->data[idx];

            tmp->col_ptr[col]++;
        }
    }

    /* Return the correct column pointers */
    for (size_t c = 0, last = 0; c < cols; c++){
        size_t t = tmp->col_ptr[c];
        tmp->col_ptr[c] = last;
        last = t;
    }

    free(*md);
    *md = tmp;
}



/**
 * C = (A * B)
 * 
 * @note A should be in CRS, B in CSC
 * @note If we want to multiply CSC times CSR set transposed to true, the
 *       result will be a CSR representation of the result.
 */

struct matrix_data *mat_mult(
    struct matrix_data *A_data, struct matrix_data *B_data,
    bool transposed
){

    

    size_t rows = (transposed ? A_data->cols : A_data->rows);
    size_t cols = (transposed ? B_data->rows : B_data->cols);
    
    if (A_data->nnz_total == 0 || B_data->nnz_total == 0){
        struct matrix_data *res = allocate_md_csr(0, rows, cols);
        std::memset(res->row_ptr, 0, sizeof(size_t) * (rows + 1));
        return res;
    }

    std::vector<double> rdata;
    std::vector<dim_t> rcol_index;
    size_t rrow_ptr[rows + 1];

    rdata.reserve(std::max(A_data->nnz_total, B_data->nnz_total));
    rcol_index.reserve(std::max(A_data->nnz_total, B_data->nnz_total));

    struct matrix_csr A = A_data->csr;
    struct matrix_csc B = B_data->csc;

    for (size_t row = 0; row < rows; row++){
        rrow_ptr[row] = rdata.size();

        size_t ai = A.row_ptr[row];
        if (ai >= A.row_ptr[row + 1])
            continue;

        for (size_t col = 0; col < cols; col++){
            ai = A.row_ptr[row];
            size_t bi = B.col_ptr[col];

            double result = 0.0;
            while (ai < A.row_ptr[row + 1] && bi < B.col_ptr[col + 1]){
                size_t aci = A.col_index[ai];
                size_t bri = B.row_index[bi];
                if (aci == bri) {
                    result += A.data[ai] * B.data[bi];
                }
                
                ai += (aci <= bri);
                bi += (bri <= aci);
            }
            if (result != 0.0) {
                rdata.push_back(result);
                rcol_index.push_back(col);
            }
        }
    }

    rrow_ptr[rows] = rdata.size();


    struct matrix_data *res = allocate_md_csr(rdata.size(), rows, cols);

    memcpy(res->data, rdata.data(), rdata.size() * sizeof(double));
    memcpy(res->col_index, rcol_index.data(), rcol_index.size() * sizeof(dim_t));
    memcpy(res->row_ptr, rrow_ptr, (rows + 1) * sizeof(size_t));

    return res;
}

/**
 * A = (A + B)
 * 
 * @note Both matrices should be in CSR representation
 * @note If we want to add two CSC matrices set transposed to true, then the
 *       result is also a correct CSC matrix
 */
void mat_add(
    struct matrix_data **A_data, struct matrix_data **B_data,
    bool transposed
){
    assert(A_data && B_data);
    assertfmt((*A_data)->cols == (*B_data)->cols, "(%zu, %zu) != (%zu, %zu) The dimensions must match!\n", (*A_data)->rows, (*A_data)->cols, (*B_data)->rows, (*B_data)->cols);
    assertfmt((*A_data)->rows == (*B_data)->rows, "(%zu, %zu) != (%zu, %zu) The dimensions must match!\n", (*A_data)->rows, (*A_data)->cols, (*B_data)->rows, (*B_data)->cols);

    struct matrix_csr A = (*A_data)->csr;
    struct matrix_csr B = (*B_data)->csr;


    const size_t rows = (transposed ? (*A_data)->cols : (*A_data)->rows);
    const size_t cols = (transposed ? (*B_data)->rows : (*B_data)->cols);

    std::vector<double> rdata;
    std::vector<dim_t> rcol_index;
    size_t rrow_ptr[rows + 1];

    rdata.reserve((*A_data)->nnz_total + (*B_data)->nnz_total);
    rcol_index.reserve((*A_data)->nnz_total + (*B_data)->nnz_total);


    for (size_t row = 0; row < rows; row++){
        // size_t row_nnz = (A.row_ptr[row + 1] - A.row_ptr[row]) + (B.row_ptr[row + 1] - B.row_ptr[row]);
        rrow_ptr[row] = rdata.size();

        size_t ai = A.row_ptr[row];
        size_t bi = B.row_ptr[row];

        while (ai < A.row_ptr[row + 1] && bi < B.row_ptr[row + 1]){
            size_t aci = A.col_index[ai];
            size_t bci = B.col_index[bi];

            double result = (A.data[ai] * (aci <= bci)) + (B.data[bi] * (bci <= aci));
            dim_t column = aci * (aci <= bci) + bci * (bci < aci);
            rdata.push_back(result);
            rcol_index.push_back(column);
            
            ai += (aci <= bci);
            bi += (bci <= aci);

        }

        while (ai < A.row_ptr[row + 1]) {
            rdata.push_back(A.data[ai]);
            rcol_index.push_back(A.col_index[ai]);
            ai++;
        }

        while (bi < B.row_ptr[row + 1]) {
            rdata.push_back(B.data[bi]);
            rcol_index.push_back(B.col_index[bi]);
            bi++;
        }
        
    }
    rrow_ptr[rows] = rdata.size();


    struct matrix_data *res = allocate_md_csr(rdata.size(), rows, cols);

    memcpy(res->data, rdata.data(), rdata.size() * sizeof(double));
    memcpy(res->col_index, rcol_index.data(), rcol_index.size() * sizeof(dim_t));
    memcpy(res->row_ptr, rrow_ptr, (rows + 1) * sizeof(size_t));

    free(*A_data);
    *A_data = res;
}


