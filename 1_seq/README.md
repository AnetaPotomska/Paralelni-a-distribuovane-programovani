# Sekvenční algoritmus

## Kompilace

```bash
CC -O3 -o seq.out seq.cpp -fopenmp
```

nebo

```bash
g++ -O3 -o seq.out seq.cpp -fopenmp
```

## Spuštění

### Konkrétní úlohy

Je potřeba si upravit řádek v `seq_slurm.sh` souboru na konkrétní parametry úlohy, která má být spuštěna. Všechny možné parametry jsou vidět v `runAllLocal.sh` skriptu.
Pro spuštění úlohy na clusteru:

```bash
sbatch -p arm_fast seq_slurm.sh
```

nebo na lokálu

```bash
./seq.out <file_name> <a>
```

### Všeho

Tento skript není spustitelný pro cluster.

```bash
./runAllLocal.sh
```
