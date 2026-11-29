#include "contracts.h"

/* алгоритм Евклида: остаток от деления, пока меньшее не станет нулём */
int gcd(int a, int b)
{
    if (a < 0)
        a = -a;
    if (b < 0)
        b = -b;
    while (b != 0) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* ряд Лейбница: pi/4 = 1 - 1/3 + 1/5 - 1/7 + ... , берём k слагаемых */
float pi(int k)
{
    double sum = 0.0;
    double sign = 1.0;
    for (int n = 0; n < k; n++) {
        sum += sign / (2.0 * n + 1.0);
        sign = -sign;
    }
    return (float)(4.0 * sum);
}
