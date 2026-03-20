cmake_minimum_required(VERSION 3.10)
project(MPI_SUMMA CXX)


if (NOT CMAKE_BUILD_TYPE)
    message(STATUS "No build type selected, default to Release")
    set(CMAKE_BUILD_TYPE "Release")
endif ()

if (USE_OPENMP)
    set(OMP_FLAG "-fopenmp")
endif()

if (DESKTOP)
    message(STATUS "Compiling for standard architecture with MPICXX")
    set(CMAKE_CXX_COMPILER mpicxx)

    set(CMAKE_CXX_FLAGS "-std=c++2a -ftrack-macro-expansion=0")
    set(CMAKE_CXX_FLAGS_RELEASE 
        "-DNDEBUG ${OMP_FLAG} -Ofast -ffast-math -fpeel-loops -fsplit-loops \
         -funswitch-loops -freciprocal-math -fassociative-math")

    
else()
    message(STATUS "Compiling for supercomputer architecture with CC")
    set(CMAKE_CXX_COMPILER CC)

    set(CMAKE_CXX_FLAGS "-std=c++2a")
    set(CMAKE_CXX_FLAGS_RELEASE "-DNDEBUG ${OMP_FLAG} -O3")
    # Other flags like -fast-math -ffp=2 didnt give performance boots but
    # made the results incorrect most probably due to accumulation of rounding erros

endif()

# Chcemy zobaczyć polecenia wywołane przez make.
set(CMAKE_VERBOSE_MAKEFILE ON)


set(SOURCES
    src/matrix.cpp
    src/summa.cpp
)

add_executable(matmul ${SOURCES})


target_link_libraries(matmul ${MPI_C_LIBRARIES})

