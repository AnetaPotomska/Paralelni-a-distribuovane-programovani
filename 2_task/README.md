# Task paralel openMP algoritmus

## Kompilace

```bash
CC -O3 -o task.out task.cpp -fopenmp
```

nebo

```bash
g++ -O3 -o task.out task.cpp -fopenmp
```

## Spuštění

### Konkrétní úlohy

Je potřeba si upravit řádek v `seq_slurm.sh` souboru na konkrétní parametry úlohy, která má být spuštěna. Všechny možné parametry jsou vidět v `runAllLocal.sh` skriptu.
Pro spuštění úlohy na clusteru:

```bash
sbatch -p arm_fast -c 48 seq_slurm.sh
```

### Všeho

Tento skript není spustitelný pro cluster.

```bash
./runAllLocal.sh
```
