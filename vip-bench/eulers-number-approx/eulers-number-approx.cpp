/*
 * calculate e=2.718..., using an interative approximation
 */

#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <vector>
using namespace std;

#include "../config.h"

#define STEPS 10000000 /* STEPS is usually a very large number eg 10000000 */

int main(void)
{
  VIP_INIT;

  for (int iters = 0; iters < 30; iters++)
  {
    VIP_ENCDOUBLE x, y;
    y = 1.0 + (1.0 / STEPS);
    x = 1.0;

    for (int steps = STEPS; steps > 0; steps--)
    {
      x = x * y;
    }
    cout << "INFO: EulersNumberApprox(" << STEPS << ") == " << VIP_DEC(x) << endl;
  }

  return 0;
}
