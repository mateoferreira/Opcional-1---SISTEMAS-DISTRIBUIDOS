#define TIME_SLEEP 0.001
#define TIME_TEST 60
#define NUM_SAMPLES ((int)(TIME_TEST / (TIME_SLEEP)))
#define _GNU_SOURCE

#include <unistd.h>
#include <stdlib.h>
#include <err.h>
#include <pthread.h>
#include <stdio.h>
#include <fcntl.h>
#include <time.h>
#include <sched.h>
#include <semaphore.h>

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
sem_t sem;

struct Thread_args {
    long long *measures;
};
typedef struct Thread_args Thread_args;

void freeMeasures (long long* measures) {
    free(measures);
}

long long* createMeasures () {
    int i;
    long long* measures;


    measures = (long long*)malloc(NUM_SAMPLES * sizeof(long long));
    if (measures == NULL) {
        return NULL;
    }

    for (i = 0; i < NUM_SAMPLES; i++)
            measures[i] = 0;

    return measures;
}

void printMeasures(long long *measures) {
    int i;
    long long sum = 0, max = 0, average = 0, min = 1000000000;

    sum = 0;
    max = 0;
    for (i = 0; i < NUM_SAMPLES; i++) {
        sum += measures[i];
        if (measures[i] > max) {
            max = measures[i];
        }  else if (measures[i] < min) {
            min = measures[i];
        }

    }

    average = sum / NUM_SAMPLES;
    printf("latencia media = %09lld ns. | max = %09lld ns | min = %09lld ns\n", average, max, min);

}


int saveMeasures (long long*measures, int is_mutex) {
    int fd;
    FILE *fd_csv;
    int i;
    char *text;

    if(is_mutex) text = "mutex.csv";
    else text = "sem.csv";
    fd = open(text, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        return 0;
	}

    fd_csv = fdopen(fd, "w");
    if (fd_csv == NULL) {
        close(fd);
        return 0;
	}

    for (i = 0; i < NUM_SAMPLES; i++) {
        fprintf(fd_csv, "%d,%09lld\n",i,measures[i]);

    }

    fclose(fd_csv);
    return 1;

}

void * handleMutex (void *arg ) {
    Thread_args *data = (Thread_args*)arg;
    long long*measures = data->measures;
    struct timespec begin, end, diff;
    long long latency;;

    for (int i = 0; i < NUM_SAMPLES; i++) {
        clock_gettime(CLOCK_MONOTONIC, &begin);
        pthread_mutex_lock(&mutex);
        clock_gettime(CLOCK_MONOTONIC, &end);
        pthread_mutex_unlock(&mutex);

        if ((end.tv_nsec - begin.tv_nsec) < 0) {
            diff.tv_sec  = end.tv_sec - begin.tv_sec - 1;
            diff.tv_nsec = 1000000000 + end.tv_nsec - begin.tv_nsec;
        } else {
            diff.tv_sec  = end.tv_sec - begin.tv_sec;
            diff.tv_nsec = end.tv_nsec - begin.tv_nsec;
        }

        latency = (diff.tv_sec * 1000000000L + diff.tv_nsec);

        measures[i] = latency;
        usleep((int)(TIME_SLEEP * 1e6));
        
    }    

	pthread_exit(NULL);
}

void * handleSem (void *arg ) {
    Thread_args *data = (Thread_args*)arg;
    long long*measures = data->measures;
    struct timespec begin, end, diff;
    long long latency;

    for (int i = 0; i < NUM_SAMPLES; i++) {
        clock_gettime(CLOCK_MONOTONIC, &begin);
        sem_wait(&sem);
        clock_gettime(CLOCK_MONOTONIC, &end);
        sem_post(&sem);

        if ((end.tv_nsec - begin.tv_nsec) < 0) {
            diff.tv_sec  = end.tv_sec - begin.tv_sec - 1;
            diff.tv_nsec = 1000000000 + end.tv_nsec - begin.tv_nsec;
        } else {
            diff.tv_sec  = end.tv_sec - begin.tv_sec;
            diff.tv_nsec = end.tv_nsec - begin.tv_nsec;
        }

        latency = (diff.tv_sec * 1000000000L + diff.tv_nsec);

        measures[i] = latency;
        usleep((int)(TIME_SLEEP * 1e6));
        
    }    

	pthread_exit(NULL);
} 

int main() {
    pthread_t threadm, threads;
    long long *measuresm, *measuress;
    Thread_args args[2];
    static int32_t latency_target_value = 0;
    int latency_target_fd;

    latency_target_fd = open("/dev/cpu_dma_latency", O_RDWR);
    if (latency_target_fd < 0) {
        err(EXIT_FAILURE, "can't open");
    }
    
    if (write(latency_target_fd, &latency_target_value, 4) != 4) {
        close(latency_target_fd);
        err(EXIT_FAILURE, "error writing");
    }

    measuresm = createMeasures();
    if (measuresm == NULL) {
        close(latency_target_fd);
        err(EXIT_FAILURE, "malloc failed");
    }
    args[0].measures = measuresm;

    sem_init(&sem, 0, 1);
    measuress = createMeasures();
    if (measuress == NULL) {
        close(latency_target_fd);
        free(measuresm);
        err(EXIT_FAILURE, "malloc failed");
    }
    
    args[1].measures = measuress;

    if (pthread_create(&threads, NULL, &handleSem, &args[1]) != 0) {
        freeMeasures(measuress);
        freeMeasures(measuresm);
        close(latency_target_fd);
        err(EXIT_FAILURE,"pthread_create");
    }

    if (pthread_create(&threadm, NULL, &handleMutex, &args[0]) != 0) {
        freeMeasures(measuress);
        freeMeasures(measuresm);
        close(latency_target_fd);
        err(EXIT_FAILURE,"pthread_create");
    }

    pthread_join(threadm, NULL);
    pthread_join(threads, NULL);

    printf("-------------------MUTEX----------------\n");
    printMeasures(measuresm);
    printf("-----------------SEMAFORO---------------\n");
    printMeasures(measuress);


    if (saveMeasures(measuress, 0) != 1) {
        freeMeasures(measuress);
        freeMeasures(measuresm);
        close(latency_target_fd);
        errx(EXIT_FAILURE, "error in csv");
    } if (saveMeasures(measuresm, 1) != 1) {
        freeMeasures(measuress);
        freeMeasures(measuresm);
        close(latency_target_fd);
        errx(EXIT_FAILURE, "error in csv");
    }

	
    freeMeasures(measuress);
    freeMeasures(measuresm);
    close(latency_target_fd);
    exit(EXIT_SUCCESS);
}
