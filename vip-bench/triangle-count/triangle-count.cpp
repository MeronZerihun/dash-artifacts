/*
This program counts the number of triangles found in a graph.
Multiplied the adjacency matrix to find the cube of the matrix then find
the trace(main diagonal summation) and divide by 6.
*/
#include <iostream>

#include "../config.h"

#define SIZE 13
using namespace std;

void multiply(VIP_ENCINT matrix1[SIZE][SIZE], VIP_ENCINT matrix2[SIZE][SIZE], VIP_ENCINT product[SIZE][SIZE])
{
	for (unsigned i = 0; i < SIZE; i++)
	{
		for (unsigned j = 0; j < SIZE; j++)
		{
			product[i][j] = 0;
			for (unsigned k = 0; k < SIZE; k++)
			{
				product[i][j] = (product[i][j] + matrix1[i][k] * matrix2[k][j]);
			}
		}
	}
}

VIP_ENCINT
trace(VIP_ENCINT cubed[SIZE][SIZE])
{
	VIP_ENCINT sum = 0;
	for (unsigned i = 0; i < SIZE; i++)
	{
		sum = (sum + cubed[i][i]);
	}
	return sum;
}

VIP_ENCINT
count(VIP_ENCINT trace)
{
	return (trace / 6);
}

int main()
{
	for (int iters = 0; iters < 500; iters++)
	{
		VIP_ENCINT squared[SIZE][SIZE], cubed[SIZE][SIZE];
		VIP_ENCINT graph[SIZE][SIZE] =
			{
				{0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0},
				{1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
				{0, 1, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0},
				{0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
				{1, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0},
				{0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0},
				{0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0},
				{0, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0},
				{0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0},
				{0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 0},
				{0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1},
				{0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0},
				{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0}};
		// {{0, 1, 1, 0}, {1, 0, 1, 1}, {1, 1, 0, 1}, {0, 1, 1, 0}};

		multiply(graph, graph, squared);
		multiply(squared, graph, cubed);
		VIP_ENCINT diagonal = trace(cubed);
		VIP_ENCINT triangleCount = count(diagonal);

		cout << "The number of triangles is: " << VIP_DEC(triangleCount) << endl;
	}
	return 0;
}
