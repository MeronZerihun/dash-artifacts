/*
 ELEMENT DISTINCTNESS ALGORITHM
 There are multiple ways of detecting whether the elements are distinct or not.
 One of the ways is to sort the elements in the array and check if the elements next to each other
 are equal or not.
 On the other hand an n^2 loop can be used to select an element from the array and check if the
 the element exists.
 The approach used in this algorithm is adding the elements in an array implementation of a binary tree
 If the elements already exists in the tree then the elements are not distinct else it is. The function
 performing the algorithm is isDistinct function.
*/
#include <iostream>
#include <limits>

#include "../config.h"

using namespace std;

#define SIZE 20
#define MAX numeric_limits<int>::max()

VIP_ENCBOOL
isDistinct(VIP_ENCINT elements[], VIP_ENCINT &dup)
{
	dup = MAX;

	for (int i = SIZE - 1; i >= 0; i--)
	{
		for (int j = 0; j < SIZE; j++)
		{
#ifdef VIP_DO_MODE
			VIP_ENCBOOL cond1 = i != j;
			VIP_ENCBOOL cond2 = elements[i] == elements[j];

			dup = VIP_CMOV(cond1 && cond2, elements[j], dup);
#else
			if (elements[i] == elements[j] && i != j)
			{
				dup = elements[j];
				return false;
			}
#endif
		}
	}

	return (dup == MAX);
}

int main(void)
{
	VIP_ENCINT dup;
	VIP_ENCINT elements1[SIZE] = {25, 97, 1, 0, 36, 22, 74, 3, 9, 12, 30, 81, 63, 148, 99, 13, 64, 49, 80, 15};
	VIP_ENCINT elements2[SIZE] = {25, 97, 1, 0, 36, 22, 74, 3, 99, 12, 30, 81, 63, 148, 99, 13, 64, 49, 99, 15};

	for (int iters = 0; iters < 500; iters++)
	{
		if (VIP_DEC(isDistinct(elements1, dup)))
			cout << "The elements of 'elements1' are distinct" << endl;
		else
			cout << "The elements of 'elements1' are not distinct (e.g., " << VIP_DEC(dup) << " is duplicated)" << endl;

		if (VIP_DEC(isDistinct(elements2, dup)))
			cout << "The elements of 'elements2' are distinct" << endl;
		else
			cout
				<< "The elements of 'elements2' are not distinct (e.g., " << VIP_DEC(dup) << " is duplicated)" << endl;
	}
	return 0;
}
