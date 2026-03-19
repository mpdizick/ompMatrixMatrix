# Makefile for CSCI 473 Assignment 4 - Matrix Matrix Multiply
# Author: Mason Dizick (mpdizick@coastal.edu)

CC       = gcc
CFLAGS   = -g -Wall -O3 -march=native
OMPFLAGS = -fopenmp
LIBS     = -lpthread -lm

# All targets
TARGETS = make_matrix print_matrix matrix_vector pth_matrix_vector \
          matrix_matrix pth_matrix_matrix omp_matrix_matrix

.PHONY: all clean clean_data test

all: $(TARGETS)

# ---- Assignment 3 targets (kept for completeness) ----
make_matrix: make_matrix.c
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

print_matrix: print_matrix.c
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

matrix_vector: matrix_vector.c
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

pth_matrix_vector: pth_matrix_vector.c
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

# ---- Assignment 4 targets ----
matrix_matrix: matrix_matrix.c timer.h
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

pth_matrix_matrix: pth_matrix_matrix.c timer.h quinn.h
	$(CC) $(CFLAGS) -o $@ $< $(LIBS)

omp_matrix_matrix: omp_matrix_matrix.c timer.h
	$(CC) $(CFLAGS) $(OMPFLAGS) -o $@ $< $(LIBS)

# ---- Test target ----
test: all
	@echo "=== Creating test matrices ==="
	./make_matrix A_test.mat 5 10
	./make_matrix B_test.mat 10 4

	@echo ""
	@echo "=== Matrix A (5x10) ==="
	./print_matrix A_test.mat

	@echo ""
	@echo "=== Matrix B (10x4) ==="
	./print_matrix B_test.mat

	@echo ""
	@echo "=== Serial matrix-matrix C1 = A*B ==="
	./matrix_matrix A_test.mat B_test.mat C1_test.mat
	./print_matrix C1_test.mat

	@echo ""
	@echo "=== Pthreads (P=2) C2 = A*B ==="
	./pth_matrix_matrix A_test.mat B_test.mat C2_test.mat 2
	./print_matrix C2_test.mat

	@echo ""
	@echo "=== Pthreads (P=4) C3 = A*B ==="
	./pth_matrix_matrix A_test.mat B_test.mat C3_test.mat 4
	./print_matrix C3_test.mat

	@echo ""
	@echo "=== OpenMP (P=2) C4 = A*B ==="
	./omp_matrix_matrix A_test.mat B_test.mat C4_test.mat 2
	./print_matrix C4_test.mat

	@echo ""
	@echo "=== Correctness check: C1 vs C2/C3/C4 ==="
	@python3 check_test.py C1_test.mat C2_test.mat C3_test.mat C4_test.mat

clean:
	rm -f $(TARGETS)

clean_data:
	rm -f *.mat
	