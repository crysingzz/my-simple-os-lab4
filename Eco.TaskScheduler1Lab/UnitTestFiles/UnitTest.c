#include "UnitTest.h"

#define MAX_TICKS 6

static EcoLSTTaskData* volatile order[MAX_TICKS];
static volatile uint32_t ticks = 0;

static void runTask(EcoLSTTaskData* job) {
    uint32_t localTick = 0;
    while (1) {
        if (job->usedTicks == localTick && ticks < MAX_TICKS) {
            order[ticks] = job;
            ticks++;
            localTick++;
        }
    }
}

static void runCase(IEcoTaskScheduler1* scheduler, IEcoVBIOS1Video* video, uint8_t row,
                    EcoLSTTaskData jobs[2], const char_t* expected, bool_t expectOnTime) {
    IEcoTask1* tasks[2] = {0};
    uint32_t finishTicks[2] = {0};
    char_t trace[MAX_TICKS] = {0};
    uint32_t i = 0;
    bool_t passed = 1;
    int16_t result = 0;

    ticks = 0;
    for (i = 0; i < 2; i++) {
        result = scheduler->pVTbl->NewTask(scheduler, runTask, &jobs[i], 0, &tasks[i]);
        if (result != 0 || tasks[i] == 0) {
            passed = 0;
            break;
        }
    }
    if (passed) {
        result = scheduler->pVTbl->Start(scheduler);
        if (result != 0) {
            passed = 0;
        }
    }

    if (ticks != jobs[0].budgetTicks + jobs[1].budgetTicks) {
        passed = 0;
    }
    for (i = 0; i < ticks; i++) {
        if (order[i] == &jobs[0]) {
            trace[i] = 'A';
            finishTicks[0] = i + 1;
        }
        else {
            trace[i] = 'B';
            finishTicks[1] = i + 1;
        }
        if (passed && trace[i] != expected[i]) {
            passed = 0;
        }
    }
    for (i = 0; i < 2; i++) {
        bool_t onTime = finishTicks[i] <= jobs[i].deadlineTicks;
        if (jobs[i].usedTicks != jobs[i].budgetTicks || onTime != expectOnTime) {
            passed = 0;
        }
        if (tasks[i] != 0) {
            tasks[i]->pVTbl->Release(tasks[i]);
        }
    }

    if (ticks > 0) {
        result = video->pVTbl->WriteString(video, 0, 0, 21, row, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, trace, ticks);
        if (result != 0) {
            passed = 0;
        }
    }
    if (passed) {
        video->pVTbl->WriteString(video, 0, 0, 30, row, CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_GREEN, "PASS", 4);
    }
    else {
        video->pVTbl->WriteString(video, 0, 0, 30, row, CHARACTER_ATTRIBUTE_FORE_COLOR_LIGHT_RED, "FAIL", 4);
    }
}

void UnitTest(IEcoTaskScheduler1* scheduler, IEcoVBIOS1Video* video) {
    EcoLSTTaskData slackChange[2] = {{8, 5, 0}, {5, 1, 0}};
    EcoLSTTaskData deadlineMiss[2] = {{1, 1, 0}, {1, 2, 0}};

    video->pVTbl->WriteString(video, 0, 0, 2, 7, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, "LST UnitTest", 12);

    video->pVTbl->WriteString(video, 0, 0, 2, 9, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Slack change", 12);
    runCase(scheduler, video, 9, slackChange, "AABAAA", 1);

    video->pVTbl->WriteString(video, 0, 0, 2, 10, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Deadline miss", 13);
    runCase(scheduler, video, 10, deadlineMiss, "BAB", 0);
}
