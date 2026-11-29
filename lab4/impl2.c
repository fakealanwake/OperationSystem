#include "contracts.h"

/* наивный нод: перебираем все делители до меньшего из чисел включительно.
   если остановиться строго раньше, нод(4, 2) получился бы 1, а это неверно */
int gcd(int a, int b)
{
    if (a < 0)
        a = -a;
    if (b < 0)
        b = -b;
    if (a == 0)
        return b;
    if (b == 0)
        return a;

    int limit = a < b ? a : b;
    int best = 1;
    for (int d = 1; d <= limit; d++) {
        if (a % d == 0 && b % d == 0)
            best = d;
    }
    return best;
}

/* формула Валлиса: pi/2 = произведение (4n^2) / (4n^2 - 1), n от 1 до k */
float pi(int k)
{
    double prod = 1.0;
    for (int n = 1; n <= k; n++) {
        double sq = 4.0 * (double)n * (double)n;
        prod *= sq / (sq - 1.0);
    }
    return (float)(2.0 * prod);
}
