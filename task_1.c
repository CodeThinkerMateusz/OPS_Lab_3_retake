#include <unistd.h>
#include <sys/types.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define ERR(source) (perror(source), fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), exit(EXIT_FAILURE))

struct Worker{
    int tid;
    int n;
    int *store;
    pthread_mutex_t *mutexes;
};




void * worker_job(void* arg){
    struct Worker* worker = (struct Worker*)arg;

    printf("Worker %d: Reporting for the night shift! \n", worker->tid);

    for(int iteration = 0; iteration < 10; iteration++) {
       
        int idx1 = rand() % worker->n;
        int idx2 = rand() % worker->n;
        
        while(idx2 == idx1) {  // upewnij się że są różne
            idx2 = rand() % worker->n;
        }
        
        usleep(100000);  // 100ms
        
        if(idx1 > idx2){
            int temp = idx1;
            idx1 = idx2;
            idx2 = temp;
        }
        pthread_mutex_lock(&worker->mutexes[idx1]);
        pthread_mutex_lock(&worker->mutexes[idx2]);

        if(worker->store[idx1] > worker->store[idx2]) {
            int temp = worker->store[idx1];
            worker->store[idx1] = worker->store[idx2];
            worker->store[idx2] = temp;
            usleep(50000);
        }
        pthread_mutex_unlock(&worker->mutexes[idx2]);
        pthread_mutex_unlock(&worker->mutexes[idx1]);
    }


    return NULL;
}



void shuffle(int *array, int n) {    
    for(int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);  
        
        int temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

void usage(){
    printf("n - number of products\n");
    printf("m - number of workers\n");
    exit(EXIT_FAILURE);
}
int main(int argc, char * argv[]){
    srand(time(NULL));
    if(argc != 3 )usage();

    int n = atoi(argv[1]);
    int m = atoi(argv[2]);

    if(n < 8 || n > 256 || m < 1 || m > 16)usage();

    int store[n];
    pthread_mutex_t mutexes[n];
    pthread_t ids[m];

    struct Worker *workers[m];
    for(int i = 0; i < n ;i++){
        store[i] = i + 1;
    }
    shuffle(store, n);

    for(int i = 0; i < n; i++) {
        if(pthread_mutex_init(&mutexes[i], NULL) != 0)
            ERR("mutex init");
    }

    for(int i = 0 ; i < m ; i++ ){
        workers[i] = malloc(sizeof(struct Worker));
        if(workers[i] == NULL)ERR("malloc");
        workers[i]->tid = i;
        workers[i]->n = n;
        workers[i]->store = store;
        workers[i]->mutexes = mutexes;

        if(pthread_create(&ids[i], NULL, worker_job, workers[i]) != 0) 
            ERR("coundn't  create thread ");
    }
    for(int i = 0 ;i<m ;i++){
        pthread_join(ids[i],NULL);
        free(workers[i]);
    }
    for(int i = 0; i < n; i++) {
        pthread_mutex_destroy(&mutexes[i]);
    }
    return 0;
}