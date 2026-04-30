#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>
#include <getopt.h>
#include <unistd.h>
#include <string.h>
#define sign(x) ((x > 0) - (x < 0))
#define max(x, y) (((x) >= (y)) ? (x) : (y))

struct AdjacencyList
{
    size_t m; // num of Clauses
    size_t n; // num of Vars
    long k;   // num of Vars per Clause
    float d;
    size_t l;
    size_t numOfEdges;

    struct Edge *allEdges;
    struct Clause *allClauses;     // m
    struct Variable *allVariables; // n
    size_t *seqVarIndices;         // variables as opposed to clauses won't appear perfectly sequential in the list of edges, so there has to be an intermediary list
};

struct Clause
{
    size_t numOfEdges; //=k
    size_t indexOfFirstOccurrence;
};

struct Variable
{
    size_t numOfEdges;
    size_t indexOfFirstIndex; // in the tree-case, the first occurrence is the child-occurrence
    float marginalProbability;
};

struct Edge
{
    size_t var;
    size_t clause;
    int sign;
    float clauseToVarPositive;
    float varToClausePositive;
};

struct AdjacencyList adjList; // global AdjacencyList
float *messageStorage;
int prevIterationIsDifferent;
int outputMessages = 0;
int outputSage = 0;
int outputText = 0;
int outputBoundaryCondition = 0;
int maxIterations = 1000;
int isTree = 0;
size_t splitVariables = 0; // number of variables that need to be 1 and 0 at the same time

int readParametersFromStdIn()
{
    int a = 0, b = 0, c = 0, amountRead;
    float d = 0;
    char buffer[100];

    // the first line contains meta data
    fgets(buffer, 100, stdin);
    amountRead = sscanf(buffer, "%d %d %d ", &a, &b, &c);

    if (amountRead == 3)
    {
        adjList.m = a;
        adjList.n = b;
        adjList.k = c;
        adjList.numOfEdges = a * b;
    }
    else if (amountRead == 2)
    {
        isTree = 1;
        amountRead = sscanf(buffer, "%d %f %d ", &a, &d, &c);
        adjList.k = a;
        adjList.d = d;
        adjList.l = c;
    }
    else
    {
        return -1;
    }
    return 0;
}

int readEdgesFromStdIn()
{
    float defaultValue = 0.5f;
    size_t currentSize = 1000, nextSize; // 1000 is completely arbitrary
    struct Edge *temp;
    adjList.allEdges = malloc(sizeof(struct Edge) * currentSize);
    if (!adjList.allEdges)
    {
        return -1;
    }

    if (isTree)
    {
        defaultValue = -0.5f;
    }

    int n = 0, total = 0;
    char buffer[500];
    long long edge = 0, clause = 0, var, maxVar = 0;
    while (fgets(buffer, 500, stdin))
    {
        total = 0;
        buffer[strcspn(buffer, "\n")] = EOF;
        while (sscanf(buffer + total, "%lld%n", &var, &n))
        {
            // printf("%lld %d\n", var, sign(var));
            total += n;
            if (edge >= currentSize)
            {
                nextSize = currentSize * 2;
                temp = realloc(adjList.allEdges, sizeof(struct Edge) * nextSize);
                if (temp)
                {
                    adjList.allEdges = temp;
                }
                else
                {
                    nextSize = currentSize + 10000; // again: arbitrary
                    temp = realloc(adjList.allEdges, sizeof(struct Edge) * nextSize);
                    if (temp)
                    {
                        adjList.allEdges = temp;
                    }
                    else
                    {
                        return -2;
                    }
                }
                currentSize = nextSize;
            }
            maxVar = max(maxVar, abs(var));
            adjList.allEdges[edge] = (struct Edge){.var = abs(var) - 1,
                                                   .clause = clause,
                                                   .sign = sign(var),
                                                   .clauseToVarPositive = defaultValue,
                                                   .varToClausePositive = defaultValue};
            edge++;
        }
        clause++;
    }
    temp = realloc(adjList.allEdges, sizeof(struct Edge) * (edge + 1));
    if (temp)
    {
        adjList.allEdges = temp;
    }
    else
    {
        return -3;
    }

    adjList.numOfEdges = edge;
    if (isTree)
    {
        adjList.m = clause;
        adjList.n = maxVar;
    }

    return 0;
}

void readClausesFromEdges()
{
    size_t currentClause = 1; // init on anything but 0 so it differs in the first iteration
    for (size_t i = 0; i < adjList.numOfEdges; i++)
    {
        if (adjList.allEdges[i].clause != currentClause)
        {
            currentClause = adjList.allEdges[i].clause;
            adjList.allClauses[currentClause].indexOfFirstOccurrence = i;
        }
        adjList.allClauses[currentClause].numOfEdges++;
    }
}

void readVariablesFromEdges()
{
    for (size_t i = 0; i < adjList.numOfEdges; i++)
    {
        adjList.allVariables[adjList.allEdges[i].var].numOfEdges++;
    }

    for (size_t i = 1; i < adjList.n; i++)
    {
        adjList.allVariables[i].indexOfFirstIndex = adjList.allVariables[i - 1].indexOfFirstIndex + adjList.allVariables[i - 1].numOfEdges;
        adjList.allVariables[i - 1].numOfEdges = 0;
    }
    adjList.allVariables[adjList.n - 1].numOfEdges = 0;

    struct Variable *currentVar;
    for (size_t i = 0; i < adjList.numOfEdges; i++)
    {
        currentVar = &adjList.allVariables[adjList.allEdges[i].var];
        adjList.seqVarIndices[currentVar->indexOfFirstIndex + currentVar->numOfEdges] = i;
        currentVar->numOfEdges++;
    }
}

void updateMessagesFromClauseToVariables(struct Clause *clause)
{
    int numOfEdges = clause->numOfEdges;
    struct Edge *currentEdge;
    float result, numerator, denominator, productOfIncoming;

    for (int i = 0; i < numOfEdges; i++) // accumulating all relevant messages to make later calculations easier
    {
        currentEdge = &adjList.allEdges[clause->indexOfFirstOccurrence + i];
        if (currentEdge->sign == 1)
        {
            messageStorage[i] = 1 - currentEdge->varToClausePositive;
        }
        else
        {
            messageStorage[i] = currentEdge->varToClausePositive;
        }
        // printf("c%zu -> v%zu  ", currentEdge->clause, currentEdge->var);
    }
    // printf("\n");

    for (int i = 0; i < numOfEdges; i++)
    {
        currentEdge = &adjList.allEdges[clause->indexOfFirstOccurrence + i];
        productOfIncoming = 1;
        for (int j = 0; j < numOfEdges; j++) // excludes the incoming message form the variable in question
        {
            if (i == j)
            {
                continue;
            }
            productOfIncoming *= messageStorage[j];
        }
        numerator = 1 - ((1 - currentEdge->sign) / 2) * productOfIncoming;
        denominator = 2 - productOfIncoming;
        result = numerator / denominator;
        // printf("(c%zu->v%zu)%f - %f = %f\n", currentEdge->clause, currentEdge->var, currentEdge->varToClausePositive, result, fabs(currentEdge->clauseToVarPositive - result));
        prevIterationIsDifferent = prevIterationIsDifferent || !(fabs(currentEdge->clauseToVarPositive - result) <= 0.000001);
        currentEdge->clauseToVarPositive = result;
    }
}

void updateMessagesFromVariableToClauses(struct Variable *variable)
{
    int numOfEdges = variable->numOfEdges;
    float productOfIncomingPositive, productOfIncomingNegative, result;
    struct Edge *currentEdge;

    for (int i = 0; i < numOfEdges; i++)
    {
        productOfIncomingPositive = 1;
        productOfIncomingNegative = 1;
        for (int j = 0; j < numOfEdges; j++)
        {
            if (i == j) // excludes the incoming message form the Function in question
            {
                continue;
            }
            currentEdge = &adjList.allEdges[adjList.seqVarIndices[variable->indexOfFirstIndex + j]];
            productOfIncomingPositive *= currentEdge->clauseToVarPositive;
            productOfIncomingNegative *= 1 - currentEdge->clauseToVarPositive;
            // printf("v%zu->c%zu  ", currentEdge->var, currentEdge->clause);
        }
        // printf("\n");
        currentEdge = &adjList.allEdges[adjList.seqVarIndices[variable->indexOfFirstIndex + i]];

        if (productOfIncomingPositive == 0.f && productOfIncomingNegative == 0.f)
        {
            result = currentEdge->clauseToVarPositive; // we keep the current value arbitrarily
        }
        else
        {
            result = productOfIncomingPositive / (productOfIncomingPositive + productOfIncomingNegative);
        }
        // printf("(v%zu->c%zu)%f - %f = %f\n", currentEdge->var, currentEdge->clause, currentEdge->varToClausePositive, result, fabs(currentEdge->clauseToVarPositive - result));
        prevIterationIsDifferent = prevIterationIsDifferent || !(fabs(currentEdge->varToClausePositive - result) <= 0.000001);
        currentEdge->varToClausePositive = result;
    }
}

float calculateEntropy()
{
    float s_a = 0, s_x = 0, s_xa = 0, productOfIncoming, productOfIncomingPositive, productOfIncomingNegative;

    struct Clause *currentClause;
    struct Variable *currentVariable;
    struct Edge *currentEdge;

    for (int i = 0; i < adjList.m; i++)
    {
        productOfIncoming = 1;
        currentClause = &adjList.allClauses[i];

        for (int j = 0; j < currentClause->numOfEdges; j++)
        {
            currentEdge = &adjList.allEdges[currentClause->indexOfFirstOccurrence + j];
            if (currentEdge->sign == 1)
            {
                productOfIncoming *= 1 - currentEdge->varToClausePositive;
            }
            else
            {
                productOfIncoming *= currentEdge->varToClausePositive;
            }
        }

        s_a += log(1 - productOfIncoming);
    }

    for (int i = 0; i < adjList.n; i++)
    {
        productOfIncomingPositive = 1;
        productOfIncomingNegative = 1;
        currentVariable = &adjList.allVariables[i];
        for (int j = 0; j < currentVariable->numOfEdges; j++)
        {
            currentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVariable->indexOfFirstIndex + j]];
            productOfIncomingPositive *= currentEdge->clauseToVarPositive;
            productOfIncomingNegative *= 1 - currentEdge->clauseToVarPositive;
        }
        s_x += log(productOfIncomingPositive + productOfIncomingNegative);
    }

    for (int i = 0; i < adjList.numOfEdges; i++)
    {
        currentEdge = &adjList.allEdges[i];
        s_xa += log(currentEdge->clauseToVarPositive * currentEdge->varToClausePositive + (1 - currentEdge->clauseToVarPositive) * (1 - currentEdge->varToClausePositive));
    }
    return s_a + s_x - s_xa;
}

void writeMessagesToStdOut(int iteration)
{
    float sc = adjList.n * log(2) + adjList.m * log(1 - pow(2, -adjList.k));
    printf("Iteration: %d ----------------\ncurrent BF-Entropy: %f < %f\nMessages:\n", iteration, calculateEntropy(), sc);

    struct Clause *currentClause;
    struct Variable *currentVariable;
    struct Edge *currentEdge;
    for (size_t i = 0; i < adjList.m; i++)
    {
        currentClause = &adjList.allClauses[i];
        printf("[c%zu] ", i);
        for (size_t j = 0; j < currentClause->numOfEdges; j++)
        {
            currentEdge = &adjList.allEdges[currentClause->indexOfFirstOccurrence + j];
            printf("-(%s)-> (v%zu)%f  ", currentEdge->sign == 1 ? "+" : "-", currentEdge->var + 1, currentEdge->clauseToVarPositive);
        }
        printf("\n");
    }
    printf("\n");
    for (size_t i = 0; i < adjList.n; i++)
    {
        currentVariable = &adjList.allVariables[i];
        printf("(v%zu) ", i + 1);
        for (size_t j = 0; j < currentVariable->numOfEdges; j++)
        {
            currentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVariable->indexOfFirstIndex + j]];
            printf("-(%s)-> [c%zu]%f  ", currentEdge->sign == 1 ? "+" : "-", currentEdge->clause, currentEdge->varToClausePositive);
        }
        printf("\n");
    }
    printf("\n");
}

void updateMessages()
{
    for (int i = 0; i < maxIterations; i++)
    {
        prevIterationIsDifferent = 0;

        for (int j = 0; j < adjList.m; j++)
        {
            updateMessagesFromClauseToVariables(&adjList.allClauses[j]);
        }

        for (int j = 0; j < adjList.n; j++)
        {
            updateMessagesFromVariableToClauses(&adjList.allVariables[j]);
        }

        if (outputMessages)
        {
            writeMessagesToStdOut(i + 1);
        }

        if (prevIterationIsDifferent == 0)
        {
            maxIterations = i + 1;
            return;
        }
    }
}

void findBoundaryCondition(int sign)
{
    struct Variable *currentVar;
    struct Clause *currentClause;
    struct Edge *currentEdge, *parentEdge;
    size_t clausesDone = 0, varsDone = 1;

    currentVar = &adjList.allVariables[0];
    for (size_t i = 0; i < currentVar->numOfEdges; i++)
    {
        currentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + i]];
        currentEdge->varToClausePositive = sign * currentEdge->sign * -1;
    }

    currentVar = &adjList.allVariables[1];
    while (clausesDone < adjList.m)
    {
        while (varsDone < adjList.n)
        {
            currentVar = &adjList.allVariables[varsDone];
            parentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex]];
            if (parentEdge->clauseToVarPositive != -0.5f)
            {
                if (currentVar->numOfEdges == 1)
                {
                    parentEdge->varToClausePositive = 0.5f;
                }
                else
                {
                    for (size_t i = 1; i < currentVar->numOfEdges; i++)
                    {
                        currentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + i]];
                        currentEdge->varToClausePositive = parentEdge->clauseToVarPositive * currentEdge->sign * -1;
                    }
                }
                varsDone++;
                continue;
            }
            break;
        }

        while (clausesDone < adjList.m)
        {
            currentClause = &adjList.allClauses[clausesDone];
            parentEdge = &adjList.allEdges[currentClause->indexOfFirstOccurrence];
            if (parentEdge->varToClausePositive != -0.5f)
            {
                for (size_t i = 1; i < currentClause->numOfEdges; i++)
                {
                    currentEdge = &adjList.allEdges[currentClause->indexOfFirstOccurrence + i];
                    currentEdge->clauseToVarPositive = parentEdge->varToClausePositive * currentEdge->sign;
                }
                clausesDone++;
                continue;
            }
            break;
        }
    }

    while (varsDone < adjList.n)
    {
        currentVar = &adjList.allVariables[varsDone];
        parentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex]];
        parentEdge->varToClausePositive = (parentEdge->clauseToVarPositive + 1) / 2; // 1 stays 1 and -1 becomes 0
        varsDone++;

        if (outputBoundaryCondition)
        {
            printf("(%zu%s)", varsDone, parentEdge->clauseToVarPositive == 1.f ? "+" : "-");
            if (varsDone == adjList.n)
            {
                printf("\n");
            }
        }
    }
}

float findRootMarginal()
{
    struct Variable *currentVar = &adjList.allVariables[adjList.n - 1];
    struct Clause *currentClause = &adjList.allClauses[adjList.m - 1];
    struct Edge *currentEdge, *parentEdge, *leftmostChild;
    size_t clausesDone = 0, varsDone = 0;
    float result, numerator, denominator, productOfIncoming, productOfIncomingPositive, productOfIncomingNegative;

    while (clausesDone < adjList.m)
    {
        while (varsDone < adjList.n - 1)
        {
            currentVar = &adjList.allVariables[adjList.n - varsDone - 1];
            if (currentVar->numOfEdges == 1)
            {
                varsDone++;
                continue;
            }

            leftmostChild = &adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + 1]];
            if (leftmostChild->clauseToVarPositive != -0.5f)
            {
                parentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex]];
                productOfIncomingPositive = 1.f;
                productOfIncomingNegative = 1.f;
                for (size_t i = 1; i < currentVar->numOfEdges; i++)
                {
                    currentEdge = &adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + i]];
                    productOfIncomingPositive *= currentEdge->clauseToVarPositive;
                    productOfIncomingNegative *= 1 - currentEdge->clauseToVarPositive;
                    currentEdge->varToClausePositive = -0.5f;
                    currentEdge->clauseToVarPositive = -0.5f;
                }

                if (productOfIncomingPositive == 0.f && productOfIncomingNegative == 0.f)
                {
                    result = 0.5f; // arbitrarily
                    splitVariables++;
                }
                else
                {
                    result = productOfIncomingPositive / (productOfIncomingPositive + productOfIncomingNegative);
                }
                parentEdge->varToClausePositive = result;
                varsDone++;
                continue;
            }
            break;
        }

        while (clausesDone < adjList.m)
        {
            currentClause = &adjList.allClauses[adjList.m - clausesDone - 1];
            leftmostChild = &adjList.allEdges[currentClause->indexOfFirstOccurrence + 1];
            if (leftmostChild->varToClausePositive != -0.5f)
            {
                parentEdge = &adjList.allEdges[currentClause->indexOfFirstOccurrence];
                productOfIncoming = 1.f;

                for (size_t i = 1; i < currentClause->numOfEdges; i++)
                {
                    currentEdge = &adjList.allEdges[currentClause->indexOfFirstOccurrence + i];
                    if (currentEdge->sign == 1)
                    {
                        productOfIncoming *= 1 - currentEdge->varToClausePositive;
                    }
                    else
                    {
                        productOfIncoming *= currentEdge->varToClausePositive;
                    }
                    currentEdge->varToClausePositive = -0.5f;
                    currentEdge->clauseToVarPositive = -0.5f;
                }

                numerator = 1 - ((1 - parentEdge->sign) / 2) * productOfIncoming;
                denominator = 2 - productOfIncoming;
                result = numerator / denominator;
                parentEdge->clauseToVarPositive = result;

                clausesDone++;
                continue;
            }
            break;
        }
    }

    productOfIncomingNegative = 1;
    productOfIncomingPositive = 1;
    currentVar = &adjList.allVariables[0];
    for (int j = 0; j < currentVar->numOfEdges; j++)
    {
        productOfIncomingNegative *= 1 - adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + j]].clauseToVarPositive;
        productOfIncomingPositive *= adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + j]].clauseToVarPositive;
        adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + j]].clauseToVarPositive = -0.5f;
        adjList.allEdges[adjList.seqVarIndices[currentVar->indexOfFirstIndex + j]].varToClausePositive = -0.5f;
    }
    currentVar->marginalProbability = productOfIncomingPositive / (productOfIncomingPositive + productOfIncomingNegative);
    return currentVar->marginalProbability;
}

void rootMarginalsBasedOnBoundaries(float *positiveMarginal, float *negativeMarginal)
{
    if (adjList.m == 0)
    {
        return;
    }

    findBoundaryCondition(+1);
    if (outputMessages)
    {
        writeMessagesToStdOut(1);
    }
    *positiveMarginal = findRootMarginal();


    findBoundaryCondition(-1);
    if (outputMessages)
    {
        writeMessagesToStdOut(2);
    }
    *negativeMarginal = findRootMarginal();
}

void writeSageCodeToStdOut()
{
    printf("exportedMessages = sorted([%f, %f", adjList.allEdges[0].clauseToVarPositive, adjList.allEdges[0].varToClausePositive);
    for (int i = 1; i < adjList.numOfEdges; i++)
    {
        printf(", %f, %f", adjList.allEdges[i].clauseToVarPositive, adjList.allEdges[i].varToClausePositive);
    }
    printf("])\n");
    printf("points(zip(range(0, len(exportedMessages)), exportedMessages)).save(\"sageOutput.pdf\")");
}

void calculateMarginals()
{
    struct Variable *currentVariable;
    float productOfIncomingPositive, productOfIncomingNegative;
    for (int i = 0; i < adjList.n; i++)
    {
        productOfIncomingNegative = 1;
        productOfIncomingPositive = 1;
        currentVariable = &adjList.allVariables[i];
        for (int j = 0; j < currentVariable->numOfEdges; j++)
        {
            productOfIncomingNegative *= 1 - adjList.allEdges[adjList.seqVarIndices[currentVariable->indexOfFirstIndex + j]].clauseToVarPositive;
            productOfIncomingPositive *= adjList.allEdges[adjList.seqVarIndices[currentVariable->indexOfFirstIndex + j]].clauseToVarPositive;
        }
        currentVariable->marginalProbability = productOfIncomingPositive / (productOfIncomingPositive + productOfIncomingNegative);
    }
}

int checkMarginalsCorrectness()
{
    calculateMarginals();

    struct Clause *currentClause;
    int containsOneCorrectValue, isOverallTrue = 1, signFormMarginal;
    for (int i = 0; i < adjList.m; i++)
    {
        currentClause = &adjList.allClauses[i];
        containsOneCorrectValue = 0;

        for (int j = 0; j < currentClause->numOfEdges; j++)
        {
            signFormMarginal = sign(adjList.allVariables[adjList.allEdges[currentClause->indexOfFirstOccurrence + j].var].marginalProbability - 0.5f);
            if (adjList.allEdges[currentClause->indexOfFirstOccurrence + j].sign == signFormMarginal)
            {
                containsOneCorrectValue = 1;
                break;
            }
        }
        if (containsOneCorrectValue == 0)
        {
            isOverallTrue = 0;
        }
    }

    return isOverallTrue;
}

void freeMemory()
{
    free(messageStorage);
    free(adjList.allVariables);
    free(adjList.seqVarIndices);
    free(adjList.allClauses);
    free(adjList.allEdges);
}

int initializeMemory()
{
    if (readParametersFromStdIn() != 0)
    {
        return 1;
    }

    if (readEdgesFromStdIn() != 0)
    {
        return -1;
    }

    adjList.allClauses = calloc(adjList.m, sizeof(struct Clause));
    if (!adjList.allClauses)
    {
        return -2;
    }
    readClausesFromEdges();

    adjList.seqVarIndices = calloc(adjList.numOfEdges, sizeof(adjList.seqVarIndices[0]));
    adjList.allVariables = calloc(adjList.n, sizeof(struct Variable));
    if (!adjList.allVariables || !adjList.seqVarIndices)
    {
        return -3;
    }
    readVariablesFromEdges();

    messageStorage = malloc(sizeof(float) * adjList.k);
    if (!messageStorage)
    {
        return -4;
    }

    return 0;
}

int handleCmdLArguments(int argc, char **argv)
{
    int c;
    while ((c = getopt(argc, argv, "vi:mstb")) != -1)
    {
        switch (c)
        {
        case 'v':
            printf("Version 2.2\n");
            return 0;

        case 'i':
            if (atoi(optarg) > 0)
            {
                maxIterations = atoi(optarg);
            }
            break;

        case 'm':
            if (outputSage || outputText)
            {
                fprintf(stderr, "-m, -s and -t are mutually exclusive\n");
                return 2;
            }
            outputMessages = 1;
            break;

        case 's':
            if (outputMessages || outputText)
            {
                fprintf(stderr, "-m, -s and -t are mutually exclusive\n");
                return 2;
            }
            outputSage = 1;
            break;

        case 't':
            if (outputMessages || outputSage)
            {
                fprintf(stderr, "-m, -s and -t are mutually exclusive\n");
                return 2;
            }
            outputText = 1;
            break;

        case 'b':
            outputBoundaryCondition = 1;
            break;

        case '?':
            if (optopt == 'i')
            {
                fprintf(stderr, "Option -%c requires an argument (int).\n", optopt);
            }
            else
            {
                fprintf(stderr, "Unknown option character\n"
                                "available options:\n\n"
                                "-v <- outputs the current version\n"
                                "-i (int) <- determins the maximum number of iterations before termination when a random instance is detected. default is 1000. Does nothing for tree instances\n"
                                "-b <- outputs the two boundary conditions that are found during the proccess of a tree instance in addition to the default output. Does nothing for random instances\n"
                                "-m <- replaces the default output with ALL messages in ALL iterations. That might be a lot\n"
                                "-s <- replaces the default output with a sagemath-program, sorting and displaying the messages of the final iteration. This only really makes sense for random instances\n"
                                "-t <- replaces the default output with a descriptive text of the same data\n"
                                "      -s, -m and -t are mutually exclusive\n");
            }
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    int retVal = handleCmdLArguments(argc, argv);
    if (retVal != 0)
    {
        return retVal;
    }

    if (isatty(fileno(stdin)))
    {
        fprintf(stderr, "requires an input in stdin\n");
        return 1;
    }

    retVal = initializeMemory();
    if (retVal > 0)
    {
        fprintf(stderr, "inputfile was not correctly formatted.\n");
        freeMemory();
        return (-1);
    }
    else if (retVal < 0)
    {
        fprintf(stderr, "memory allocation with m = %zu, n = %zu, k = %zu, d = %f, l = %zu failed.\n", adjList.m, adjList.n, adjList.k, adjList.d, adjList.l);
        freeMemory();
        return (-2);
    }

    size_t m, n, k, l;
    float d;
    int hasConverged, iterations, marginalsMakeValidAssignment;
    float entropy, theoreticalEntropyBound, positiveMarginal, negativeMarginal;

    if (isTree)
    {
        rootMarginalsBasedOnBoundaries(&positiveMarginal, &negativeMarginal);
    }
    else
    {
        updateMessages();

        if (outputSage)
        {
            writeSageCodeToStdOut();
            freeMemory();
            return 0;
        }
    }

    if (outputMessages)
    {
        freeMemory();
        return 0;
    }

    if (isTree)
    {
        k = adjList.k;
        d = adjList.d;
        l = adjList.l;

        if (outputText)
        {
            printf("Instance with k = %zu, d = %f and l = %zu has a positive root-marginal of %f and a negative root-marginal of %f. the difference is %f. %zu variables needed to be both true and false\n", k, d, l, positiveMarginal, negativeMarginal, positiveMarginal - negativeMarginal, splitVariables);
        }
        else
        {
            printf("(%zu, %f, %zu, %f, %f, %f, %zu)\n", k, d, l, positiveMarginal, negativeMarginal, positiveMarginal - negativeMarginal, splitVariables);
        }
    }
    else
    {
        m = adjList.m;
        n = adjList.n;
        k = adjList.k;
        hasConverged = !prevIterationIsDifferent;
        iterations = maxIterations;
        marginalsMakeValidAssignment = checkMarginalsCorrectness();
        entropy = calculateEntropy();
        theoreticalEntropyBound = adjList.n * log(2) + adjList.m * log(1 - pow(2, -adjList.k));

        if (outputText)
        {
            printf("Instance with m = %zu, n = %zu and k = %zu %s in %d iterations. The marginal probabilities%s describe a valid assignment. The Bethe-Free-Entropy of the final iteration was %f, while the theoretical upper bound is %f\n", m, n, k, (hasConverged) ? "has converged" : "did not converge", iterations, (marginalsMakeValidAssignment) ? "" : " do NOT", entropy, theoreticalEntropyBound);
        }
        else
        {
            printf("(%zu, %zu, %zu, %d, %d, %d, %f, %f)\n", m, n, k, hasConverged, iterations, marginalsMakeValidAssignment, entropy, theoreticalEntropyBound);
        }
    }

    freeMemory();
    return 0;
}