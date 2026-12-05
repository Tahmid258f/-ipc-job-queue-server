#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <sys/stat.h>

#include "worker.hpp"
#include "job_manager.hpp"

using namespace std;

int failures = 0;

void check(bool ok, const string &name)
{
    cout << (ok ? "  ok    " : "  FAIL  ") << name << endl;

    if (!ok)
        failures++;
}

void writeFile(const string &path, const string &text)
{
    ofstream file(path);
    file << text;
}

Job wordCountJob(const string &path)
{
    Job job = createJob(1000, WORD_COUNT, MEDIUM, 0);
    strncpy(job.inputData, path.c_str(), sizeof(job.inputData) - 1);
    return job;
}

int main()
{
    mkdir("build", 0755);

    string result;

    writeFile("build/wc_simple.txt", "one two three\nfour five\n");
    check(countWords("build/wc_simple.txt", result) && result == "2 lines, 5 words, 24 characters", "counts lines, words and characters");

    writeFile("build/wc_spaces.txt", "  lots   of\t\tspace  \n\n\nend");
    check(countWords("build/wc_spaces.txt", result) && result == "3 lines, 4 words, 26 characters", "extra spaces, tabs and empty lines are not words");

    writeFile("build/wc_empty.txt", "");
    check(countWords("build/wc_empty.txt", result) && result == "0 lines, 0 words, 0 characters", "an empty file has nothing");

    check(!countWords("build/no_such_file.txt", result) && result.find("Cannot open file") == 0, "a missing file fails");
    check(!countWords("build", result) && result.find("Cannot read file") == 0, "a folder fails");

    Job good = wordCountJob("samples/sample.txt");
    check(executeJob(good, 1) && good.status == COMPLETED && string(good.result) == "4 lines, 46 words, 251 characters", "the worker counts the sample file");

    Job missing = wordCountJob("build/no_such_file.txt");
    check(!executeJob(missing, 1) && missing.status == FAILED, "the worker marks a missing file FAILED");

    check(jobProblem(wordCountJob("")) != "", "an empty path is refused");
    check(jobProblem(wordCountJob("a\nb")) != "", "a path with a new line is refused");
    check(jobProblem(wordCountJob("samples/sample.txt")) == "", "a normal path is accepted");
    check(jobTypeName(WORD_COUNT) == "Word Count", "the job type has a name");

    remove("build/wc_simple.txt");
    remove("build/wc_spaces.txt");
    remove("build/wc_empty.txt");

    return failures == 0 ? 0 : 1;
}
