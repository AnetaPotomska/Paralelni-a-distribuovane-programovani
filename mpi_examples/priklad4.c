#include "mpi.h"
#include <stdio.h>
#include <string.h>

#define LENGTH 100

int main(int argc, char** argv) {
    int my_rank;
    int p;
    int dest;
    int tag = 1;
    int source;
    MPI_Status status;
    char message[LENGTH];
    int m = 100;
    int flag;

    /* start up MPI */
    MPI_Init(&argc, &argv);

    /* find out process rank */
    MPI_Comm_rank(MPI_COMM_WORLD, &my_rank);

    /* find out number of processes */
    MPI_Comm_size(MPI_COMM_WORLD, &p);

    if (my_rank != 0) { // slave
        /* create message */
        sprintf(message, "Greetings from process %d!", my_rank);
        dest = 0;
        /* length of message is strlen(message)+1 to send '\0' */
        /* blocking send */
        // 1 pointer na buffer = message, většinou dynamické
        // 2 a 3 kolik bytů se pošle (tolik násobků toho typu se posílá)
        // 3 typ byte se hodí pro složitější
        // 4 komu poslí zde master
        // 5 tag slouží např. pro filtraci - hodí se protože potřebujeme oddělit zprávy pro práci a pro konec 
        MPI_Send(message, strlen(message) + 1, MPI_CHAR, dest, tag, MPI_COMM_WORLD);
    }
    else { // master
        /* my_rank == 0 */
        printf("There are %d processes.\n", p);
        for (source = 1;source < p;) { // pro p=20, 1 master, 19 slavů
            /* checking if message has arrived */
            // I znamená že je neblokující
            // čekám od kohokoliv 1 a s jakýmkoliv tagem 2
            // všechno dojde a čeká ve frontě
            // status je struktura, ze které vidím, kdo poslal, tag, chyba v přenosu, jak ta zpráva byla dlouhá
            MPI_Iprobe(MPI_ANY_SOURCE, MPI_ANY_TAG, MPI_COMM_WORLD, &flag, &status);
            if (flag) {
                /* receiving message by blocking receive */
                // díky probu nemůže nastat deadlock
                // 1 zpráva se přijímá do paměťového bufferu - adresa pointeru
                // 2 a 3 říká jak je velký buffer (není problém když se zpráva vejde)
                MPI_Recv(&message, LENGTH, MPI_CHAR, MPI_ANY_SOURCE, MPI_ANY_TAG, MPI_COMM_WORLD, &status);
                printf("%s\n", message);
                source++;
            }
        }
    }

    /* shut down MPI */
    // nezapomenout - jinak možný kill všech procesů
    MPI_Finalize();

    return 0;
}




