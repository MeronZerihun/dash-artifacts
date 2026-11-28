# VIP-Bench Benchmark Suite

The VIP-Bench is a collection of benchmarks used to evaluated privacy computation frameworks that process encrypted data. The programs are selected for their increased demands for data privacy. This README file focuses on the details that are relevant for evaluating the performance and a detailed description of the benchmark suite from the original authors can be found in the [ORIGINAL-README](./ORIGINAL-README.md) doc.

## Building the Benchmarks for Dash
We configure the benchmark suite, which requires creating two symbolic links in the top-level directory: one for the Makefile configuration and one for the C++ compilation configuration. We define our encrypted data libraries under the [lib/](./lib/) directory and configure VIP-Bench to utilize the libraries using the following commands:

```bash
ln -sf configs/config.mk.dash config.mk
ln -sf configs/config.h.dash config.h
```

We use the native and encrypted execution modes to evaluate the performance of benchmarks.

- Native mode - MODE=na - This mode runs the benchmark in its original non-privatized form. This should be the baseline that we compare against to evaluate Dash's overheads over unprotected computation.
- Encrypted mode - MODE=enc - This mode runs the benchmarks in its privatized mode with data-oblivious execution and assumes full encryption support. The configured data layout depends on the security protection and encryption support considered. We consider [configs.(h/mk).](./configs/):
     
     - `se` for data confidentiality
     - `dash` for complete Dash guarantees
     - `dash-ae` for Dash with authenticated encryption support


## Evaluated Benchmarks 

We evaluate the following subset of benchmarks:

- **Bubble Sort** - Sorts an array of integers using the bubble sort algorithm. The integer values being sorted are completely privatized.

- **Distinctness** - Tests an array of integers to see if they are all disinct, returns the first duplicate. The test array values and their distinctness results are all privatized.

- **Edit Distance** - Computes the edit distance between short genetic sequences. The genomic input data and computed edit distances are all privatized.

- **Eulers Number Approximation** - Calculate e=2.718, using an interative approximation. The approximate value of e is privatized.

- **FFT Integer** - Computes an integer Fast Fourier Transform computation. The input signal values and the produced FFT analysis are all privatized.

- **Flood Fill** - Performs a graphical flood fill operation on a 2D privatized image, with an algorithm that is naively O(N^4). The image being filled and the location of the start of the flood fill are all privatized.

- **Gradient Descent** - Computes the Gradient Descent of a fixed data set. The input integer data set and the computed gradient are all privatized.

- **Kadanes Algorithm** - Finds the maximum sum of a contiguous subarray in a given privatized integer array. The input array of integers and the location of the maximum subsum are all privatized.

- **Keplers Equation Calculator** - Performs orbital trajectory calculations using five Kepler's Equation solvers. The orbital parameters and the computed trajectory are all privatized.

- **Linear Discriminant Analysis** - Performs linear discriminant anaylsis of a privatized fixed data set. The input integer data set and the computed discriminant are all privatized.

- **Mersenne Twister** - A privatized random number generator based on Mersenne's Twister. The state of the RNG and the random values it produces are all privatized.

- **Minimum Spanning Tree** - Finds the minimal spanning tree of a graph (via Kruscal's algorithm over the graph's adjacency matrix). The graph and the discovered minimal spanning tree are privatized.

- **MNIST CNN** - A 7-layer CNN model performing training and inference on the MNIST handwriting data set. The CNN weights, inputs, CNN outputs are all privatized.

- **Nonlinear NN** - A collection of popular non-linear activation functions utilized in neural networks (e.g., LeakyReLU). The inputs to the activation functions and their computed results are all privatized.

- **Netwon-Raphson Solver** - Computes a square-root value using a Newton-Raphson solver. The inputs and outputs of the solver are privatized.

- **Parrondo's Paradox** - A game theory based solver that simulates Parrondo's paradox. The inputs and outputs of the solver are privatized.

- **Radians to Degrees** - Converts a vector of radian measurements to degrees. The input vector of radians and the computed degree values are all privatized.
 
- **Shortest Path** - Solves the all-pairs shortest path problem using the Floyd-Warshall algorithm. The input graph and the computed path are all privatized.

- **String Search** - Implements the moderately efficient naive data-oblivious string search algorithm. This search algorithm is O(N*M), where N is the the length of the string searched and M is the length of the string to be located. All string data, including the string search database and the search string are privatized.

- **TEA Cipher** - A TEA (Tiny Encryption Algorithm) cipher that runs on privatized data. The cipher key and inputs and the encrypted output are all privatized.

- **Triangle Count** - Computes the triangle count for a fixed privatized graph. The input graph and the computed triangle count are all privatized.
