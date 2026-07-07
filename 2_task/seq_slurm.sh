#!/bin/bash

# Nastavení řídících parametrů plánovače Slurm
#SBATCH --job-name=task
#SBATCH --output="%x-%J.out"
#SBATCH --error="%x-%J.err"

# Aktivace HPE CPE
#source /etc/profile.d/zz-cray-pe.sh

# Nastavení proměných prostředí pro naplánovanou úlohu
#module load cray-mvapich2_pmix_nogpu/2.3.7
#module load cray-mvapich2_pmix_nogpu

# Za příkazem srun napsat cestu k programu i s jeho argumenty, který se má spustit na naplánovaných výpočetních uzlech
TASKS=(
"graf_35_25.txt	12"	
"graf_35_25.txt	17"	
"graf_40_8.txt 15"	
"graf_40_8.txt 20"	
"graf_40_15.txt	15"	
"graf_40_15.txt	20"	
)

for task in "${TASKS[@]}"; do
  INPUT_FILE=$(echo $task | awk '{print $1}')
  A=$(echo $task | awk '{print $2}')
  srun ./task.out $INPUT_FILE $A
done

exit 0
