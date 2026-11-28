#include <stdio.h>
#include <stdlib.h>
#include <time.h>
// #include "../common/utils.h"

// include build configuration defines
#include "../config.h"

#define DATASET_SIZE 256
// #define DATASET_SIZE 20

// total swaps executed so far
unsigned long swaps = 0;

void print_data(VIP_ENCINT *data, unsigned size)
{
  fprintf(stdout, "DATA DUMP:\n");
  for (unsigned i = 0; i < size; i++)
    fprintf(stdout, "  data[%u] = %d\n", i, VIP_DEC(data[i]));

  // check the array
  for (unsigned i = 0; i < DATASET_SIZE - 1; i++)
  {
    if (VIP_DEC(data[i]) > VIP_DEC(data[i + 1]))
    {
      fprintf(stdout, "ERROR: data is not properly sorted.\n");
      abort();
    }
  }
  fprintf(stdout, "INFO: %lu swaps executed.\n", swaps);
  fprintf(stdout, "INFO: data is properly sorted.\n");
}

void bubblesort(VIP_ENCINT *data, unsigned size)
{
  for (unsigned i = 0; i < size - 1; i++)
  {
#ifndef VIP_DO_MODE
    bool swapped = false;
#endif /* !VIP_DO_MODE */
    for (unsigned j = 0; j < size - i - 1; j++)
    {
#ifndef VIP_DO_MODE
      if (data[j] > data[j + 1])
      {
        VIP_ENCINT tmp = data[j];
        data[j] = data[j + 1];
        data[j + 1] = tmp;
        swapped = true;
        swaps++;
      }
#else  /* VIP_DO_MODE */
      VIP_ENCBOOL do_swap = data[j] > data[j + 1];
      VIP_ENCINT tmp = data[j];
      data[j] = VIP_CMOV(do_swap, data[j + 1], data[j]);
      data[j + 1] = VIP_CMOV(do_swap, tmp, data[j + 1]);
      swaps++;
#endif /* VIP_DO_MODE */
    }
#ifndef VIP_DO_MODE
    // done?
    if (!swapped)
      break;
#endif /* !VIP_DO_MODE */
  }
}

int main(void)
{
  // initialize the privacy enhanced execution target
  VIP_INIT;
  int udata[DATASET_SIZE];
  // initialize the pseudo-RNG
  mysrand(42);
  // mysrand(time(NULL));

  // initialize the array to sort
  for (unsigned i = 0; i < DATASET_SIZE; i++)
  {
    udata[i] = myrand();
  }

  for (int iters = 0; iters < 200; iters++)
  {

    VIP_ENCINT data[DATASET_SIZE];

    // initialize enc data
    for (unsigned i = 0; i < DATASET_SIZE; i++)
      data[i] = udata[i];

    // print_data(data, DATASET_SIZE);
    bubblesort(data, DATASET_SIZE);
    print_data(data, DATASET_SIZE);
  }

  return 0;
}
