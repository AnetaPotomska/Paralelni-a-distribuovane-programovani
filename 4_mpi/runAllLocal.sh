#!/bin/bash

PROGRAM=./mpi.out

mpirun -n 4 ${PROGRAM} graf_10_5.txt	5	
mpirun -n 4 ${PROGRAM} graf_10_6b.txt	5	
mpirun -n 4 ${PROGRAM} graf_10_7.txt	5	
mpirun -n 4 ${PROGRAM} graf_15_14.txt	5	
mpirun -n 4 ${PROGRAM} graf_20_7.txt	7	
mpirun -n 4 ${PROGRAM} graf_20_7.txt	10	
mpirun -n 4 ${PROGRAM} graf_20_12.txt	10	
mpirun -n 4 ${PROGRAM} graf_20_17.txt	10	
mpirun -n 4 ${PROGRAM} graf_30_10.txt	10	
mpirun -n 4 ${PROGRAM} graf_30_10.txt	15	
mpirun -n 4 ${PROGRAM} graf_30_20.txt	15	
mpirun -n 4 ${PROGRAM} graf_32_22.txt	10	
mpirun -n 4 ${PROGRAM} graf_32_25.txt	12	
mpirun -n 4 ${PROGRAM} graf_35_25.txt	12	
mpirun -n 4 ${PROGRAM} graf_35_25.txt	17	
mpirun -n 4 ${PROGRAM} graf_40_8.txt	15	
mpirun -n 4 ${PROGRAM} graf_40_8.txt	20	
mpirun -n 4 ${PROGRAM} graf_40_15.txt	15	
mpirun -n 4 ${PROGRAM} graf_40_15.txt	20	
mpirun -n 4 ${PROGRAM} graf_40_25.txt	20