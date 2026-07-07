# Task paralel openMP algoritmus

## Lokální prvotní nastavení

```bash
sudo apt install mpich
```

## Kompilace

Pokud překládáte distribuovanou MPI aplikaci, musíte zajistit nahrání MPI modulu, na clusteru je to distribuce mvapich, která je součástí Cray prostředí. Postup je následující:

```bash
module load cray-mvapich2_pmix_nogpu
```

### Cluster

```bash
CC -O3 -o mpi.out mpi.cpp -fopenmp
```

### Lokál

```bash
mpiCC -O3 -o mpi.out mpi.cpp -fopenmp
```

## Spuštění

### Cluster

Je potřeba si upravit řádek v `parallel_slurm.sh` souboru na konkrétní parametry úlohy, která má být spuštěna. Všechny možné parametry jsou vidět v `runAllLocal.sh` skriptu.
Pro spuštění úlohy na clusteru:

```bash
sbatch -p arm_fast -N 4 -c 48 parallel_slurm.sh
```

N a n značí počet procesů a c počet vláken každého procesu.

### Lokál

```bash
mpirun -n 4 ./mpi.out graf_40_25.txt	20
```

## Další

sledování fronty na clusteru celkově

```bash
squeue
```

detaily aktuálně běžící úlohy

```bash
sstat
```

detaily již proběhlé úlohy

```bash
sacct
```

smazání úlohy

```bash
scancel
```
