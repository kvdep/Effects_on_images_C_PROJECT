#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 10

int main() {
	printf("%d", N);
	int mas[N]; 
	srand(time(NULL));
	for (unsigned int i = 0; i < N; i++)mas[i] = rand();
	for (unsigned int i = 0; i < N; ++i)printf("%d\n", mas[i]);
	return 0;
}
