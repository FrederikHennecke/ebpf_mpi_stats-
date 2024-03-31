#include <stdio.h>
#include <stdlib.h>
#include <mpi.h>
#include <random>
#include <ctime>

void swap(int * arr, int i, int j){
  int t = arr[i];
  arr[i] = arr[j];
  arr[j] = t;
}


/* (bubble) sort array v; array is of length n */
void bubblesort(int * arr, int n){
  int i, j;
  for (i = 0; i < n; ++i)
    for (j = 0; j < n - i - 1; ++j)
      if (arr[j] > arr[j+1])
        swap(arr, j, j+1);
}


// merge two sorted arrays with mergesort
int * merge(int * arr1, int n1, int * arr2, int n2)
{
  int * result = (int *)malloc((n1 + n2) * sizeof(int));
  int i = 0;
  int j = 0;
  for (int k = 0; k < n1 + n2; k++) {
    if (i >= n1) {
      result[k] = arr2[j];
      j++;
    }
    else if (j >= n2 || arr1[i] < arr2[j]) {
      result[k] = arr1[i];
      i++;
    }
    else {
      result[k] = arr2[j];
      j++;
    }
  }
  return result;
}


int main(int argc, char ** argv){
  int n;
  int * data = nullptr;
  int chunk_size, local_chunk_size;
  int * chunk;
  int returned_chunk_size;
  int * other;
  int step;
  int number_of_processes, id;
  MPI_Status status;
  double elapsed_time;
  FILE * file = nullptr;
  int i;

  MPI_Init(&argc, &argv);
  MPI_Comm_size(MPI_COMM_WORLD, &number_of_processes);
  MPI_Comm_rank(MPI_COMM_WORLD, &id);

  if (id == 0) {
    // read size of data
    n = atoi(argv[1]);
    // compute chunk size
    chunk_size = n/number_of_processes; if (n%number_of_processes) chunk_size++;

    // make random data
    std::mt19937 rng(std::time(nullptr));
    std::uniform_int_distribution<int> distribution(1,n);
    data = (int *)malloc(number_of_processes*chunk_size * sizeof(int));
    for (i = 0; i < n; i++)
      data[i] = distribution(rng);
    // pad data with 0 -- doesn't matter
    for (i = n; i < number_of_processes*chunk_size; i++)
      data[i] = 0;
  }

  // start the timer
  MPI_Barrier(MPI_COMM_WORLD);
  elapsed_time = - MPI_Wtime();

  // broadcast size
  MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);

  // compute chunk size
  chunk_size = n/number_of_processes; if (n%number_of_processes) chunk_size++;

  // scatter data
  chunk = (int *)malloc(chunk_size * sizeof(int));
  MPI_Scatter(data, chunk_size, MPI_INT, chunk, chunk_size, MPI_INT, 0, MPI_COMM_WORLD);
  free(data);
  data = nullptr;

  // compute size of own chunk and sort it
  local_chunk_size = (n >= chunk_size * (id+1)) ? chunk_size : n - chunk_size * id;
  bubblesort(chunk, local_chunk_size);

  // merge all returned arrays
  for (step = 1; step < number_of_processes; step = 2*step) {
    if (id % (2*step)!=0) {
      // id is no multiple of 2*step: send chunk to id-step and exit loop
      MPI_Send(chunk, local_chunk_size, MPI_INT, id-step, 0, MPI_COMM_WORLD);
      break;
    }
    // id is multiple of 2*step: merge in chunk from id+step (if it exists)
    if (id+step < number_of_processes) {
      // compute size of chunk to be received
      returned_chunk_size = (n >= chunk_size * (id+2*step)) ? chunk_size * step : n - chunk_size * (id+step);
      // receive other chunk
      other = (int *)malloc(returned_chunk_size * sizeof(int));
      MPI_Recv(other, returned_chunk_size, MPI_INT, id+step, 0, MPI_COMM_WORLD, &status);
      // merge and free memory
      data = merge(chunk, local_chunk_size, other, returned_chunk_size);
      free(chunk);
      free(other);
      chunk = data;
      local_chunk_size = local_chunk_size + returned_chunk_size;
    }
  }

  // stop the timer
  elapsed_time += MPI_Wtime();

  // print out timer
  if (id == 0) 
    printf("Bubblesort %d ints on %d procs: %f secs\n", n, number_of_processes, elapsed_time);
  

  MPI_Finalize();
  return 0;
}
