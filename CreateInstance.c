#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <getopt.h>
#include <ctype.h>
#include <gsl/gsl_rng.h>
#include <gsl/gsl_randist.h>
#define min(x, y) (((x) <= (y)) ? (x) : (y))

int m = 20, n = 10, k = 3, l = 2;
double d = 3;

void createRandomInstance()
{
    int randomSign, randomVar, varsInCurrentClause[n];

    srand(time(NULL) + getpid());
    printf("%d %d %d\n", m, n, k);
    for (int i = 0; i < m; i++) // for each of the m clauses
    {
        memset(varsInCurrentClause, -1, sizeof(varsInCurrentClause));

        for (int o = 0; o < k; o++) // for each of the k variables
        {
            randomVar = (((((rand() & 255) << 8 | (rand() & 255)) << 8 | (rand() & 255)) << 7 | (rand() & 127)) % n - 1) + 1; // should make well-distributed 32 bit ints. rand() by itself only does 16
            for (int j = 0; j < k; j++)                                                                                       // check if the variable is already persent
            {
                if (randomVar == varsInCurrentClause[j])
                {
                    o--; // roll a new variable and repeat
                    break;
                }
                if (varsInCurrentClause[j] == -1)
                {
                    varsInCurrentClause[j] = randomVar;
                    break;
                }
            }
        }
        for (int j = 0; j < k; j++) // check if the variable is already persent
        {
            randomSign = (rand() % 2) * 2 - 1;
            printf("%d ", randomSign * (varsInCurrentClause[j] + 1));
        }
        printf("\n");
    }
}

int createTreeInstance()
{
    int randomSign;
    srand(getpid());
    const gsl_rng_type *T;
    gsl_rng *r;

    gsl_rng_env_setup();
    T = gsl_rng_default;
    r = gsl_rng_alloc(T);

    size_t startOfLayer = 1, endOfLayer = 1, mostRecentVar = 1;

    printf("%d %f %d\n", k, d, l);
    for (size_t i = 0; i < l; i++)
    {
        for (size_t j = startOfLayer; j <= endOfLayer; j++)
        {
            for (size_t amountOfClauses = gsl_ran_poisson(r, d); amountOfClauses > 0; amountOfClauses--)
            {
                randomSign = gsl_rng_uniform_int(r, 2) * 2 - 1;
                printf("%ld ", randomSign * j);
                for (size_t p = 0; p < k - 1; p++)
                {
                    mostRecentVar++;
                    randomSign = gsl_rng_uniform_int(r, 2) * 2 - 1;
                    printf("%ld ", randomSign * mostRecentVar);
                }
                printf("\n");
            }
        }
        startOfLayer = endOfLayer + 1;
        endOfLayer = mostRecentVar;
    }
    gsl_rng_free(r);
    return 0;
}

int main(int argc, char **argv)
{

    int c, rUsed = 0, tUsed = 0;
    while ((c = getopt(argc, argv, "vrm:n:k:td:l:")) != -1)
    {
        switch (c)
        {
        case 'r':
            if (tUsed)
            {
                printf("-t and -r are mutually exclusive\n");
                return 1;
            }
            rUsed = 1;
            break;

        case 't':
            if (rUsed)
            {
                printf("-t and -r are mutually exclusive\n");
                return 1;
            }
            tUsed = 1;
            break;

        case 'v':
            printf("Version 2.1\n");
            return 0;

        case 'm':
            if (atoi(optarg) > 0)
            {
                m = atoi(optarg);
            }
            break;
        case 'n':
            if (atoi(optarg) > 0 && atoi(optarg) >= k)
            {
                n = atoi(optarg);
            }
            break;
        case 'k':
            if (atoi(optarg) > 0 && atoi(optarg) <= n)
            {
                k = atoi(optarg);
            }
            break;
        case 'd':
            sscanf(optarg, "%lf", &d);
            break;
        case 'l':
            if (atoi(optarg) > 0)
            {
                l = atoi(optarg);
            }
            break;
        case '?':
            if (optopt == 'm' || optopt == 'n' || optopt == 'k' || optopt == 'd' || optopt == 'l')
            {
                fprintf(stderr, "Option -%c requires an argument (int).\n", optopt);
            }
            else
            {
                fprintf(stderr, "Unknown option character\n"
                                "available options:\n"
                                "-v <- prints version\n"
                                "-r <- prints a random k-SAT instance with the given parameters\n"
                                "-r <- prints a tree-shaped k-SAT instance with the given parameters\n"
                                "-m (int) <- determins the number of clauses in random instances. Default is 20\n"
                                "-n (int) <- determins the number of variables in random instances. Default is 10\n"
                                "-k (int) <- determins the number of Variables per clause in random instances. Default is 3\n"
                                "-d (int) <- influences the poison-distribution determining the number of times each variable appears in tree instances. Default is 3\n"
                                "-l (int) <- determins the number of layers in tree instances. Default is 2\n");
            }
            return 1;
        }
    }

    if (!rUsed && !tUsed)
    {
        printf("either -t or -r are necessary\n");
        return 1;
    }

    if (rUsed)
    {
        createRandomInstance();
    }
    if (tUsed)
    {
        if (createTreeInstance())
        {
            fprintf(stderr, "memory allocation failed\n");
            return 1;
        }
    }

    return 0;
}