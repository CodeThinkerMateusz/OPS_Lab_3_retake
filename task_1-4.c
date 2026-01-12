#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <stdbool.h>

#define ERR(source) (perror(source), fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), exit(EXIT_FAILURE))

struct SharedData {
    int *store;
    int n;
    pthread_mutex_t *mutexes;
    int work_done;  // flaga zakończenia pracy
    pthread_mutex_t flag_mutex;  // mutex dla flagi
};

struct Worker{
    int tid;
    struct SharedData *shared;
};

void lock_all(pthread_mutex_t *mutexes, int n) {
    for(int i = 0; i < n; i++) {
        pthread_mutex_lock(&mutexes[i]);
    }
}

void unlock_all(pthread_mutex_t *mutexes, int n) {
    for(int i = 0; i < n; i++) {
        pthread_mutex_unlock(&mutexes[i]);
    }
}

void print_store(int *store, int n) {
    printf("Store state: [");
    for(int i = 0; i < n; i++) {
        printf("%d", store[i]);
        if(i < n - 1) printf(", ");
    }
    printf("]\n");
}

void shuffle(int *array, int n) {    
    for(int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);  
        
        int temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

int is_work_done(struct SharedData *shared) {
    pthread_mutex_lock(&shared->flag_mutex);
    int done = shared->work_done;
    pthread_mutex_unlock(&shared->flag_mutex);
    return done;
}

void set_work_done(struct SharedData *shared) {
    pthread_mutex_lock(&shared->flag_mutex);
    shared->work_done = 1;
    pthread_mutex_unlock(&shared->flag_mutex);
}

void* signal_handler_thread(void* arg) {
    struct SharedData* shared = (struct SharedData*)arg;
    sigset_t set;
    int sig;
    
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGALRM);
    sigaddset(&set, SIGUSR1);
    
    // Ustaw pierwszy alarm
    alarm(1);
    
    while(1) {
        sigwait(&set, &sig);
        
        if(sig == SIGINT) {
            printf("SIGINT received - ending work\n");
            set_work_done(shared);
            break;
        }
        else if(sig == SIGALRM) {
            // Zablokuj całą tablicę
            lock_all(shared->mutexes, shared->n);
            
            print_store(shared->store, shared->n);
            
            unlock_all(shared->mutexes, shared->n);
            
            // Ustaw następny alarm
            alarm(1);
        }
        else if(sig == SIGUSR1) {
            printf("SIGUSR1 received - reshuffling store\n");
            
            // Zablokuj całą tablicę
            lock_all(shared->mutexes, shared->n);
            
            shuffle(shared->store, shared->n);
            
            unlock_all(shared->mutexes, shared->n);
        }
    }
    
    return NULL;
}

void* worker_job(void* arg){
    struct Worker* worker = (struct Worker*)arg;
    struct SharedData* shared = worker->shared;

    printf("Worker %d: Reporting for the night shift!\n", worker->tid);

    while(!is_work_done(shared)) {
        int idx1 = rand() % shared->n;
        int idx2 = rand() % shared->n;
        
        while(idx2 == idx1) {
            idx2 = rand() % shared->n;
        }
        
        usleep(100000);  // 100ms
        
        if(is_work_done(shared)) break;
        
        if(idx1 > idx2){
            int temp = idx1;
            idx1 = idx2;
            idx2 = temp;
        }
        
        pthread_mutex_lock(&shared->mutexes[idx1]);
        pthread_mutex_lock(&shared->mutexes[idx2]);

        if(shared->store[idx1] > shared->store[idx2]) {
            int temp = shared->store[idx1];
            shared->store[idx1] = shared->store[idx2];
            shared->store[idx2] = temp;
            usleep(50000);
        }
        
        pthread_mutex_unlock(&shared->mutexes[idx2]);
        pthread_mutex_unlock(&shared->mutexes[idx1]);
    }

    printf("Worker %d: Finishing shift\n", worker->tid);
    return NULL;
}

void usage(){
    printf("n - number of products\n");
    printf("m - number of workers\n");
    exit(EXIT_FAILURE);
}

int main(int argc, char * argv[]){
    srand(time(NULL));
    if(argc != 3) usage();

    int n = atoi(argv[1]);
    int m = atoi(argv[2]);

    if(n < 8 || n > 256 || m < 1 || m > 16) usage();

    int store[n];
    pthread_mutex_t mutexes[n];
    pthread_t ids[m];
    pthread_t signal_thread;

    // Blokuj sygnały dla głównego wątku i workerów
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGALRM);
    sigaddset(&set, SIGUSR1);
    pthread_sigmask(SIG_BLOCK, &set, NULL);

    // Inicjalizacja shared data
    struct SharedData shared;
    shared.store = store;
    shared.n = n;
    shared.mutexes = mutexes;
    shared.work_done = 0;
    pthread_mutex_init(&shared.flag_mutex, NULL);

    struct Worker *workers[m];
    
    for(int i = 0; i < n; i++){
        store[i] = i + 1;
    }
    shuffle(store, n);

    for(int i = 0; i < n; i++) {
        if(pthread_mutex_init(&mutexes[i], NULL) != 0)
            ERR("mutex init");
    }

    // Utwórz wątek obsługi sygnałów
    if(pthread_create(&signal_thread, NULL, signal_handler_thread, &shared) != 0)
        ERR("couldn't create signal thread");

    // Utwórz wątki pracowników
    for(int i = 0; i < m; i++){
        workers[i] = malloc(sizeof(struct Worker));
        if(workers[i] == NULL) ERR("malloc");
        workers[i]->tid = i;
        workers[i]->shared = &shared;

        if(pthread_create(&ids[i], NULL, worker_job, workers[i]) != 0) 
            ERR("couldn't create thread");
    }
    
    // Czekaj na wątek sygnałów
    pthread_join(signal_thread, NULL);
    
    // Czekaj na wszystkich pracowników
    for(int i = 0; i < m; i++){
        pthread_join(ids[i], NULL);
        free(workers[i]);
    }
    
    pthread_mutex_destroy(&shared.flag_mutex);
    
    for(int i = 0; i < n; i++) {
        pthread_mutex_destroy(&mutexes[i]);
    }
    
    printf("All workers finished. Program ending.\n");
    return 0;
}