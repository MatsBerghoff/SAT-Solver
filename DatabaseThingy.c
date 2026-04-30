#include <getopt.h>
#include <stdio.h>
#include <sqlite3.h>
#include <unistd.h>
#include <string.h>

sqlite3 *DB;

static int initializeCallback(void *data, int argc, char **argv, char **azColName)
{
    *(int *)data = 1;
    return 0;
}

int initializeDB()
{
    char *errorMessage;
    int failed = 0;
    int randomExists = 0, treeExists = 0;

    failed = sqlite3_exec(DB, "SELECT name FROM sqlite_master WHERE type='table' AND name='Random';", initializeCallback, &randomExists, &errorMessage);
    if (failed)
    {
        sqlite3_free(errorMessage);
        return failed;
    }

    failed = sqlite3_exec(DB, "SELECT name FROM sqlite_master WHERE type='table' AND name='Tree';", initializeCallback, &treeExists, &errorMessage);
    if (failed)
    {
        sqlite3_free(errorMessage);
        return failed;
    }

    if (!randomExists)
    {
        const char dbStructure[] = "CREATE TABLE Random("
                                   "m                      INT, "
                                   "n                      INT, "
                                   "k                      INT, "
                                   "hasConverged           INT, "
                                   "iterations             INT, "
                                   "marginalsAreSolution   INT, "
                                   "randomsAreSolution     INT, "
                                   "entropy                REAL, "
                                   "entropyLimit           REAL );";

        failed = sqlite3_exec(DB, dbStructure, NULL, 0, &errorMessage);
        if (failed)
        {
            sqlite3_free(errorMessage);
            return failed;
        }
    }

    if (!treeExists)
    {
        const char dbStructure[] = "CREATE TABLE Tree("
                                   "k                      INT, "
                                   "d                      REAL, "
                                   "l                      INT, "
                                   "marginalPBoundary      REAL, "
                                   "marginalNBoundary      REAL, "
                                   "marginalDifference     REAL, "
                                   "undefinedVars          INT );";

        failed = sqlite3_exec(DB, dbStructure, NULL, 0, &errorMessage);
        if (failed)
        {
            sqlite3_free(errorMessage);
            return failed;
        }
    }

    sqlite3_free(errorMessage);
    return 0;
}

static int convergenceOverAlphaCallback(void *data, int argc, char **argv, char **azColName)
{
    printf("p = p + point([%s, %s], rgbcolor=hue(%s*0.7))\n", argv[0], argv[1], argv[1]);
    return 0;
}

int convergenceOverAlpha()
{
    char *errorMessage;
    int failed = 0;
    char sqlCall[] = "SELECT (CAST(m AS REAL)/CAST(n AS REAL)) as a, AVG(hasConverged) FROM Random WHERE a < 30 GROUP BY a";

    printf("p = point([])\n");

    failed = sqlite3_exec(DB, sqlCall, convergenceOverAlphaCallback, NULL, &errorMessage);
    if (failed)
    {
        sqlite3_free(errorMessage);
        return failed;
    }

    printf("p.save(\"ConvergenceOverAlpha.png\", axes_labels=[\"a\",\"convergence-percentage\"])\n");

    sqlite3_free(errorMessage);
    return 0;
}

static int convergenceOverMandNCallback(void *data, int argc, char **argv, char **azColName)
{
    printf("p = p + point([%s, %s, %s], rgbcolor=hue(%s*0.7))\n", argv[0], argv[1], argv[2], argv[2]);
    return 0;
}

int convergenceOverMandN()
{
    char *errorMessage;
    int failed = 0;
    char sqlCall[] = "SELECT m , n , AVG(hasConverged) FROM Random GROUP BY m, n";

    printf("p = point([])\n");

    failed = sqlite3_exec(DB, sqlCall, convergenceOverMandNCallback, NULL, &errorMessage);
    if (failed)
    {
        sqlite3_free(errorMessage);
        return failed;
    }

    printf("p.save(\"ConvergenceOverMandN.png\", figsize=10, aspect_ratio=[1,1,2000])\n");

    sqlite3_free(errorMessage);
    return 0;
}

static int marginalSolutionOverMandNCallback(void *data, int argc, char **argv, char **azColName)
{
    printf("p = p + point([%s, %s, %s], rgbcolor=hue(%s*0.7))\n", argv[0], argv[1], argv[2], argv[2]);
    return 0;
}

int marginalSolutionOverMandN()
{
    char *errorMessage;
    int failed = 0;
    char sqlCall[] = "SELECT m , n , AVG(marginalsAreSolution) FROM Random GROUP BY m, n";

    printf("p = point([])\n");

    failed = sqlite3_exec(DB, sqlCall, marginalSolutionOverMandNCallback, NULL, &errorMessage);
    if (failed)
    {
        sqlite3_free(errorMessage);
        return failed;
    }

    printf("p.save(\"MarginalSolutionOverMandN.png\", figsize=10, aspect_ratio=[1,1,2000])\n");

    sqlite3_free(errorMessage);
    return 0;
}

static int randomSolutionOverMandNCallback(void *data, int argc, char **argv, char **azColName)
{
    printf("p = p + point([%s, %s, %s], rgbcolor=hue(%s*0.7))\n", argv[0], argv[1], argv[2], argv[2]);
    return 0;
}

int randomSolutionOverMandN()
{
    char *errorMessage;
    int failed = 0;
    char sqlCall[] = "SELECT m , n , AVG(randomsAreSolution) FROM Random GROUP BY m, n";

    printf("p = point([])\n");

    failed = sqlite3_exec(DB, sqlCall, randomSolutionOverMandNCallback, NULL, &errorMessage);
    if (failed)
    {
        sqlite3_free(errorMessage);
        return failed;
    }

    printf("p.save(\"RandomSolutionOverMandN.png\")\n");

    sqlite3_free(errorMessage);
    return 0;
}

static int marginalDiffOverDCallback(void *data, int argc, char **argv, char **azColName)
{
    printf("p = p + point([%s, %s], rgbcolor=hue(%s*0.7))\n", argv[0], argv[1], argv[1]);
    return 0;
}

int marginalDiffOverD()
{
    char *errorMessage;
    int failed = 0;
    char sqlCall[] = "SELECT d, AVG(marginalDifference) FROM Tree GROUP BY d";

    printf("p = point([])\n");

    failed = sqlite3_exec(DB, sqlCall, marginalDiffOverDCallback, NULL, &errorMessage);
    if (failed)
    {
        sqlite3_free(errorMessage);
        return failed;
    }

    printf("p.save(\"MarginalDiffOverD.png\")\n");

    sqlite3_free(errorMessage);
    return 0;
}

int addData()
{
    char *errorMessage;
    char buffer[100];
    char sqlCall[200];
    int failed = 0;
    int i = 1;
    size_t dump_t;
    float dump_f;
    int dump_i;

    while (fgets(buffer, sizeof(buffer), stdin))
    {

        if (sscanf(buffer, "(%zu, %zu, %zu, %d, %d, %d, %d, %f, %f)", &dump_t, &dump_t, &dump_t, &dump_i, &dump_i, &dump_i, &dump_i, &dump_f, &dump_f) == 9)
        {
            snprintf(sqlCall, sizeof(sqlCall), "INSERT INTO Random VALUES%s;", buffer);
        }
        else if (sscanf(buffer, "(%zu, %f, %zu, %f, %f, %f, %d)", &dump_t, &dump_f, &dump_t, &dump_f, &dump_f, &dump_f, &dump_i) == 7)
        {
            snprintf(sqlCall, sizeof(sqlCall), "INSERT INTO Tree VALUES%s;", buffer);
        }
        else
        {
            return 0;
        }

        failed = sqlite3_exec(DB, sqlCall, NULL, NULL, &errorMessage);
        if (failed)
        {
            printf("reading fo line %d failed. skipped to next line. contents: %s\n", i, buffer);
        }
        i++;
    }
    sqlite3_free(errorMessage);
    return 0;
}

int main(int argc, char **argv)
{
    char *name;
    int c, failed, nUsed = 0, dUsed = 0, rUsed = 0, tUsed = 0;
    while ((c = getopt(argc, argv, "vn:drt")) != -1)
    {
        switch (c)
        {
        case 'v':
            printf("Version 1.1\n");
            return 0;

        case 'n':
            nUsed = 1;
            name = optarg;
            break;

        case 'd':
            dUsed = 1;
            break;

        case 'r':
            rUsed = 1;
            break;

        case 't':
            tUsed = 1;
            break;

        case '?':
            if (optopt == 'n')
            {
                fprintf(stderr, "Option -%c requires an argument (example.db).\n", optopt);
            }
            else
            {
                fprintf(stderr, "TODO");
            }
            return 1;
        }
    }

    if (!nUsed)
    {
        fprintf(stderr, "-n [fileName.db] is necessary\n");
    }

    failed = sqlite3_open(name, &DB);
    if (failed)
    {
        fprintf(stderr, "Opening failed\n");
        return failed;
    }

    failed = initializeDB();
    if (failed)
    {
        fprintf(stderr, "Table creation failed\n");
        sqlite3_close(DB);
        return failed;
    }

    if (dUsed)
    {
        if (isatty(fileno(stdin)))
        {
            fprintf(stderr, "when -d is used, the data is given via stdin\n");
            sqlite3_close(DB);
            return 2;
        }

        if (addData())
        {
            fprintf(stderr, "error while reading data\n");
            sqlite3_close(DB);
            return 3;
        }
    }

    if (rUsed)
    {
        failed = convergenceOverAlpha();
        if (failed)
        {
            fprintf(stderr, "convergenceOverAlpha query failed(%d)\n", failed);
        }

        failed = convergenceOverMandN();
        if (failed)
        {
            fprintf(stderr, "convergenceOverMandN query failed(%d)\n", failed);
        }

        failed = marginalSolutionOverMandN();
        if (failed)
        {
            fprintf(stderr, "marginalSolutionOverMandN query failed(%d)\n", failed);
        }

        // failed = randomSolutionOverMandN();
        // if (failed)
        // {
        //     fprintf(stderr, "randomSolutionOverMandN query failed(%d)\n", failed);
        // }
    }

    if (tUsed)
    {
        failed = marginalDiffOverD();
        if (failed)
        {
            fprintf(stderr, "marginalDiffOverD query failed(%d)\n", failed);
        }
    }

    sqlite3_close(DB);
    return 0;
}