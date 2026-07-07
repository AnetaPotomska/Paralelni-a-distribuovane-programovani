#!/bin/bash

# Nastavení řídících parametrů plánovače Slurm
#SBATCH --job-name=mpi
#SBATCH --output="%x-%J.out"
#SBATCH --error="%x-%J.err"
#SBATCH --exclusive

# Aktivace HPE CPE
source /etc/profile.d/zz-cray-pe.sh

export MV2_HOMOGENEOUS_CLUSTER=1
export MV2_SUPPRESS_JOB_STARTUP_PERFORMANCE_WARNING=1
#export CRAY_OMP_CHECK_AFFINITY=TRUE

# Nastavení proměných prostředí pro naplánovanou úlohu
#module load cray-mvapich2_pmix_nogpu/2.3.7
module load cray-mvapich2_pmix_nogpu

export MV2_ENABLE_AFFINITY=0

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
  srun ./mpi.out $INPUT_FILE $A
done

exit 0
