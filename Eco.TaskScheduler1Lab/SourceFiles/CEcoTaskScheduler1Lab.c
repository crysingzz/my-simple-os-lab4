/*
 * <кодировка символов>
 *   Cyrillic (UTF-8 with signature) - Codepage 65001
 * </кодировка символов>
 *
 * <сводка>
 *   CEcoTaskScheduler1Lab_C761620F
 * </сводка>
 *
 * <описание>
 *   Данный исходный код описывает реализацию интерфейсов CEcoTaskScheduler1Lab_C761620F
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2018 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */

#include "IEcoSystem1.h"
#include "IEcoInterfaceBus1.h"
#include "IEcoInterfaceBus1MemExt.h"
#include "CEcoTaskScheduler1Lab.h"
#include "CEcoTask1Lab.h"

/* Выделяем память под один экземпляр */
CEcoTaskScheduler1Lab_C761620F g_xCEcoTaskScheduler1Lab_C761620F = {0};

/* Резервируем область под статические задачи */
#define MAX_STATIC_TASK_COUNT   3
CEcoTask1Lab_C761620F g_xCEcoTask1List_C761620F[MAX_STATIC_TASK_COUNT] = {0};

/* Резервируем область под стеки статических задач */
#define TASK_STACK_WORDS              4096
#define MAX_STATIC_STACK_TASK_COUNT   (TASK_STACK_WORDS * MAX_STATIC_TASK_COUNT)
__attribute__((aligned(16)))
uint64_t g_xCEcoStackTask1List_C761620F[MAX_STATIC_STACK_TASK_COUNT] = {0};

/* Контекст */
uint64_t * volatile g_pxCurrentTCB_C761620F = 0;

uint64_t g_indx = 0;

typedef struct __attribute__((may_alias)) EcoTaskFrame {
    uint64_t simd[64];
    uint64_t fpcr, fpsr, elr, spsr;
    uint64_t x0, padding, x1To29[29], lr;
} EcoTaskFrame;
typedef char EcoTaskFrameSizeCheck[sizeof(EcoTaskFrame) == 800 ? 1 : -1];

#define CORE0_TIMER_CONTROL (*(volatile uint32_t*)0x40000040UL)
#define CNTPNSIRQ 1
#define CNTP_CTL_ENABLE 1UL
#define TASK_INITIAL_SPSR 0x345

typedef void (*TimerIrq)(void);
extern TimerIrq setTimerIrqAddress(TimerIrq handler);
extern TimerIrq volatile RPi_TimerIrqAddr;

static void taskReturned(void) {
    g_xCEcoTaskScheduler1Lab_C761620F.m_pCurrentTask->remainingTicks = 0;
    while (1) {
        __asm__ volatile ("wfi");
    }
}

/*
 *
 * <сводка>
 *   Функция TaskSwitchContext
 * </сводка>
 *
 * <описание>
 *   Функция 
 * </описание>
 *
 */

/*__attribute__((naked))*/ void CEcoTaskScheduler1Lab_C761620F_TaskSwitchContext(CEcoTaskScheduler1Lab_C761620F* pCMe) {

    /*
        //if (g_pxCurrentTCB_C761620F == (uint64_t*)&g_xCEcoTask1List_C761620F[g_indx] && g_xCEcoTask1List_C761620F[g_indx].pfunc != 0) {

          //  g_pxCurrentTCB_C761620F = (uint64_t*)&g_xCEcoTask1List_C761620F[g_indx];
        //}

   // g_xCEcoTaskScheduler1Lab_C761620F.m_pIArmTimer->pVTbl->Reset(g_xCEcoTaskScheduler1Lab_C761620F.m_pIArmTimer);
     */
    CEcoTask1Lab_C761620F* bestTask = 0;
    int64_t minSlack = 0;
    uint32_t i = 0;
    for (i = 0; i < MAX_STATIC_TASK_COUNT; i++) {
        int64_t slack = 0;
        CEcoTask1Lab_C761620F* task = &pCMe->m_pTaskList[i];
        if (task->pfunc == 0 || task->remainingTicks == 0) {
            continue;
        }
        slack = (int64_t)task->data->deadlineTicks - pCMe->m_nowTicks - task->remainingTicks;
        if (bestTask == 0 || slack < minSlack ||
            (slack == minSlack && task->registrationOrder < bestTask->registrationOrder)) {
            bestTask = task;
            minSlack = slack;
        }
    }
    pCMe->m_pCurrentTask = bestTask;
}

/*
 *
 * <сводка>
 *   Функция TimerHandler
 * </сводка>
 *
 * <описание>
 *   Функция 
 * </описание>
 *
 */
void CEcoTaskScheduler1Lab_C761620F_TimerHandler(void) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = &g_xCEcoTaskScheduler1Lab_C761620F;
    CEcoTask1Lab_C761620F* current = pCMe->m_pCurrentTask;

    /* Сохранение контекста текущей задачи */
    /*
    //__asm volatile (
    //"STP 	X0, X1, [SP, #-0x10]! \n"
    //"STP 	X2, X3, [SP, #-0x10]! \n"
    //"STP 	X4, X5, [SP, #-0x10]! \n"
    //"STP 	X6, X7, [SP, #-0x10]! \n"
    //"STP 	X8, X9, [SP, #-0x10]! \n"
    //"STP 	X10, X11, [SP, #-0x10]!\n"
    //"STP 	X12, X13, [SP, #-0x10]!\n"
    //"STP 	X14, X15, [SP, #-0x10]!\n"
    //"STP 	X16, X17, [SP, #-0x10]!\n"
    //"STP 	X18, X19, [SP, #-0x10]!\n"
    //"STP 	X20, X21, [SP, #-0x10]!\n"
    //"STP 	X22, X23, [SP, #-0x10]!\n"
    //"STP 	X24, X25, [SP, #-0x10]!\n"
    //"STP 	X26, X27, [SP, #-0x10]!\n"
    //"STP 	X28, X29, [SP, #-0x10]!\n"
    //"STP 	X30, XZR, [SP, #-0x10]!\n"
    //"MRS		X3, SPSR_EL1\n"
    //"MRS		X2, ELR_EL1\n"
    //"STP 	X2, X3, [SP, #-0x10]!\n"
    //"LDR 	X0, =g_pxCurrentTCB_C761620F \n"
    //"LDR 	X1, [X0] \n"
    //"MOV 	X0, SP \n"
    //"STR 	X0, [X1] \n"
    //);
     */
    if (current == 0) {
        pCMe->m_pKernelSp = g_pxCurrentTCB_C761620F;
        __asm__ volatile ("mrs %0, cntpct_el0" : "=r"(pCMe->m_nextCompare));
    }
    else {
        current->m_sp = (byte_t*)g_pxCurrentTCB_C761620F;
        if (current->remainingTicks > 0) {
            current->remainingTicks--;
        }
        current->data->usedTicks++;
        pCMe->m_nowTicks++;
    }
    /* Переключение контекста задач */
    CEcoTaskScheduler1Lab_C761620F_TaskSwitchContext(pCMe);

    /* Востановление контекста следующей задачи */
    /*
    //__asm volatile ( "LDR		X0, =g_pxCurrentTCB_C761620F \n"
    //"LDR		X1, [X0] \n"
    //"LDR		X0, [X1] \n"
    //"MOV		SP, X0 \n"
    //"LDP 	X2, X3, [SP], #0x10 \n"
    //"MSR		SPSR_EL1, X3 \n"
    //"MSR		ELR_EL1, X2 \n"
    //"LDP 	X30, XZR, [SP], #0x10 \n"
    //"LDP 	X28, X29, [SP], #0x10 \n"
    //"LDP 	X26, X27, [SP], #0x10 \n"
    //"LDP 	X24, X25, [SP], #0x10 \n"
    //"LDP 	X22, X23, [SP], #0x10 \n"
    //"LDP 	X20, X21, [SP], #0x10 \n"
    //"LDP 	X18, X19, [SP], #0x10 \n"
    //"LDP 	X16, X17, [SP], #0x10 \n"
    //"LDP 	X14, X15, [SP], #0x10 \n"
    //"LDP 	X12, X13, [SP], #0x10 \n"
    //"LDP 	X10, X11, [SP], #0x10 \n"
    //"LDP 	X8, X9, [SP], #0x10 \n"
    //"LDP 	X6, X7, [SP], #0x10 \n"
    //"LDP 	X4, X5, [SP], #0x10 \n"
    //"LDP 	X2, X3, [SP], #0x10 \n"
    //"LDP 	X0, X1, [SP], #0x10 \n"
    //"ERET \n"
    //);
     */
    
    if (pCMe->m_pCurrentTask == 0) {
        __asm__ volatile (
            "msr cntp_ctl_el0, xzr\n"
            "isb" ::: "memory");
        g_pxCurrentTCB_C761620F = pCMe->m_pKernelSp;
        return;
    }
    g_pxCurrentTCB_C761620F = (uint64_t*)pCMe->m_pCurrentTask->m_sp;
    pCMe->m_nextCompare += pCMe->m_timerPeriod;
    __asm__ volatile (
        "msr cntp_cval_el0, %0\n"
        "isb" :: "r"(pCMe->m_nextCompare) : "memory");
}


/*
 *
 * <сводка>
 *   Функция QueryInterface
 * </сводка>
 *
 * <описание>
 *   Функция QueryInterface для интерфейса IEcoTaskScheduler1Lab
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_QueryInterface(/* in */ IEcoTaskScheduler1Ptr_t me, /* in */ const UGUID* riid, /* out */ void** ppv) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателей */
    if (me == 0 || ppv == 0) {
        return ERR_ECO_POINTER;
    }

    /* Проверка и получение запрошенного интерфейса */
    if ( IsEqualUGUID(riid, &IID_IEcoTaskScheduler1) ) {
        *ppv = &pCMe->m_pVTblIScheduler;
        pCMe->m_pVTblIScheduler->AddRef((IEcoTaskScheduler1*)pCMe);
    }
    else if ( IsEqualUGUID(riid, &IID_IEcoUnknown) ) {
        *ppv = &pCMe->m_pVTblIScheduler;
        pCMe->m_pVTblIScheduler->AddRef((IEcoTaskScheduler1*)pCMe);
    }
    else {
        *ppv = 0;
        return ERR_ECO_NOINTERFACE;
    }
    return ERR_ECO_SUCCESS;
}

/*
 *
 * <сводка>
 *   Функция AddRef
 * </сводка>
 *
 * <описание>
 *   Функция AddRef для интерфейса IEcoTaskScheduler1Lab
 * </описание>
 *
 */
static uint32_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_AddRef(/* in */ IEcoTaskScheduler1Ptr_t me) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }

    return atomicincrement_int32_t(&pCMe->m_cRef);
}

/*
 *
 * <сводка>
 *   Функция Release
 * </сводка>
 *
 * <описание>
 *   Функция Release для интерфейса IEcoTaskScheduler1Lab
 * </описание>
 *
 */
static uint32_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Release(/* in */ IEcoTaskScheduler1Ptr_t me) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателя */
    if (me == 0 ) {
        return -1;
    }

    /* Уменьшение счетчика ссылок на компонент */
    atomicdecrement_int32_t(&pCMe->m_cRef);

    /* В случае обнуления счетчика, освобождение данных экземпляра */
    if ( pCMe->m_cRef == 0 ) {
        deleteCEcoTaskScheduler1Lab_C761620F((IEcoTaskScheduler1*)pCMe);
        return 0;
    }
    return pCMe->m_cRef;
}

/*
 *
 * <сводка>
 *   Функция Init
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Init(/*in*/IEcoTaskScheduler1Ptr_t me, /*in*/ IEcoInterfaceBus1Ptr_t pIBus) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 || pIBus == 0) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция InitWith
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_InitWith(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ IEcoInterfaceBus1Ptr_t pIBus, /*in*/ voidptr_t heapStartAddress, /*in*/ uint32_t size) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;
    int16_t result = -1;

    /* Проверка указателей */
    if (me == 0 || pIBus == 0 || pCMe->m_pIArmTimer != 0) {
        return result;
    }

    /* Инициализация данных */
    pCMe->m_pTaskList = g_xCEcoTask1List_C761620F;
    pCMe->m_pIBus = pIBus;

    /* Получение интерфейса для работы с программируемым таймером */
    result = pCMe->m_pIBus->pVTbl->QueryComponent(pCMe->m_pIBus, &CID_EcoTimer1, 0, &IID_IEcoTimer1, (void**) &pCMe->m_pIArmTimer);
    /* Проверка */
    if (result != 0 || pCMe->m_pIArmTimer == 0) {
        return -1;
    }
    pCMe->m_pIArmTimer->pVTbl->AddRef(pCMe->m_pIArmTimer);
    pCMe->m_pIArmTimer->pVTbl->set_Interval(pCMe->m_pIArmTimer, 1000000);

    return 0;
}

/*
 *
 * <сводка>
 *   Функция NewTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_NewTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ voidptr_t address, /*in*/ voidptr_t data, /*in*/ uint32_t stackSize, /* out */ IEcoTask1** ppITask) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;
    int32_t indx = 0;
    uint32_t frameWords = sizeof(EcoTaskFrame) / sizeof(uint64_t);
    uint64_t* pxTopOfStack = 0;
    EcoLSTTaskData* params = data;

    /* Проверка указателей */
    if (ppITask == 0) {
        return -1;
    }
    *ppITask = 0;
    if (me == 0 || pCMe->m_pTaskList == 0 || pCMe->m_pCurrentTask != 0) {
        return -1;
    }
    if (address == 0 || params == 0 || params->budgetTicks == 0) {
        return -1;
    }
    if (stackSize > TASK_STACK_WORDS * sizeof(uint64_t) - sizeof(EcoTaskFrame)) {
        return -1;
    }

    /* Проверяем указатель пула статических задач */
    for (indx = 0; indx < MAX_STATIC_TASK_COUNT; indx++) {
        CEcoTask1Lab_C761620F* task = &pCMe->m_pTaskList[indx];
        if (task->pfunc == 0) {
            EcoTaskFrame* frame = 0;
            task->pfunc = address;
            task->m_cRef = 1;
            pxTopOfStack = &g_xCEcoStackTask1List_C761620F[(indx + 1) * TASK_STACK_WORDS];
            while (frameWords > 0) {
                pxTopOfStack--;
                *pxTopOfStack = 0;
                frameWords--;
            }
            frame = (EcoTaskFrame*)pxTopOfStack;
            frame->x0 = (uint64_t)params;
            frame->elr = (uint64_t)address;
            frame->spsr = TASK_INITIAL_SPSR;
            frame->lr = (uint64_t)taskReturned;
            task->m_sp = (byte_t*)frame;
            task->m_pVTblITask = &g_x81A466F4C27540B1B33D0661E5470F1BVTbl_C761620F;
            params->usedTicks = 0;
            task->data = params;
            task->remainingTicks = params->budgetTicks;
            task->registrationOrder = g_indx;
            g_indx++;
            *ppITask = (IEcoTask1*)task;
            return 0;
            break;
        }
    }
    return -1;
}

/*
 *
 * <сводка>
 *   Функция DeleteTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_DeleteTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t taskId) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция SuspendTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_SuspendTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t taskId) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция ResumeTask
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_ResumeTask(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t taskId) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция RegisterInterrupt
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_RegisterInterrupt(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t number, /*in*/ voidptr_t handlerAddress, /*in*/ int32_t flag) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 || number != CNTPNSIRQ || handlerAddress == 0 || flag != 0 || RPi_TimerIrqAddr != 0) {
        return -1;
    }

    setTimerIrqAddress((TimerIrq)handlerAddress);
    return 0;
}

/*
 *
 * <сводка>
 *   Функция UnRegisterInterrupt
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_UnRegisterInterrupt(/*in*/ IEcoTaskScheduler1Ptr_t me, /*in*/ uint16_t number) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;

    /* Проверка указателей */
    if (me == 0 || number != CNTPNSIRQ || RPi_TimerIrqAddr == 0 || pCMe->m_pCurrentTask != 0) {
        return -1;
    }

    setTimerIrqAddress(0);
    return 0;
}

/*
 *
 * <сводка>
 *   Функция Start
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Start(/*in*/ IEcoTaskScheduler1Ptr_t me) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;
    uint64_t frequencyHz = 0;
    uint32_t intervalUs = 0;
    uint64_t savedMask = 0;
    uint64_t savedControl = 0;
    uint64_t savedCompare = 0;
    uint32_t savedRouting = 0;
    int16_t result = -1;

    /* Проверка указателей */
    if (me == 0 || pCMe->m_pIArmTimer == 0 || pCMe->m_pCurrentTask != 0) {
        return -1;
    }

    /* Запускаем таймер */
    /* pCMe->m_pIArmTimer->pVTbl->Start(pCMe->m_pIArmTimer); */
    __asm__ volatile ("mrs %0, cntfrq_el0" : "=r"(frequencyHz));
    __asm__ volatile ("mrs %0, cntp_ctl_el0" : "=r"(savedControl));
    intervalUs = pCMe->m_pIArmTimer->pVTbl->get_Interval(pCMe->m_pIArmTimer);
    pCMe->m_timerPeriod = frequencyHz * intervalUs / 1000000u;
    if (pCMe->m_timerPeriod == 0 || (savedControl & CNTP_CTL_ENABLE) != 0) {
        return -1;
    }

    __asm__ volatile (
        "mrs %0, daif\n"
        "msr daifset, #2" : "=r"(savedMask) :: "memory");
    /* Установка обработчика прерывания программируемого таймера */
    result = me->pVTbl->RegisterInterrupt(me, CNTPNSIRQ, CEcoTaskScheduler1Lab_C761620F_TimerHandler, 0);
    if (result != 0) {
        __asm__ volatile ("msr daif, %0" :: "r"(savedMask) : "memory");
        return -1;
    }
    __asm__ volatile ("mrs %0, cntp_cval_el0" : "=r"(savedCompare));
    savedRouting = CORE0_TIMER_CONTROL;
    CORE0_TIMER_CONTROL = 1u << CNTPNSIRQ;
    pCMe->m_pKernelSp = 0;
    pCMe->m_nowTicks = 0;

    /* Передаем управление задаче */
    __asm__ volatile (
        "dsb sy\n"
        "msr cntp_tval_el0, xzr\n"
        "msr cntp_ctl_el0, %0\n"
        "isb\n"
        "msr daifclr, #2"
        :: "r"(CNTP_CTL_ENABLE) : "memory");
    while (pCMe->m_pKernelSp == 0) {
    }

    __asm__ volatile (
        "msr daifset, #2\n"
        "msr cntp_cval_el0, %0\n"
        "msr cntp_ctl_el0, %1\n"
        "isb"
        :: "r"(savedCompare), "r"(savedControl) : "memory");
    CORE0_TIMER_CONTROL = savedRouting;
    result = me->pVTbl->UnRegisterInterrupt(me, CNTPNSIRQ);
    __asm__ volatile ("msr daif, %0" :: "r"(savedMask) : "memory");
    return result;
}

/*
 *
 * <сводка>
 *   Функция Stop
 * </сводка>
 *
 * <описание>
 *   Функция
 * </описание>
 *
 */
static int16_t ECOCALLMETHOD CEcoTaskScheduler1Lab_C761620F_Stop(/*in*/ struct IEcoTaskScheduler1* me) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/*
 *
 * <сводка>
 *   Функция Init
 * </сводка>
 *
 * <описание>
 *   Функция инициализации экземпляра
 * </описание>
 *
 */
int16_t ECOCALLMETHOD initCEcoTaskScheduler1Lab_C761620F(/*in*/ IEcoTaskScheduler1Ptr_t me, /* in */ struct IEcoUnknown *pIUnkSystem) {
    /*CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)me;*/

    /* Проверка указателей */
    if (me == 0 ) {
        return -1;
    }

    return 0;
}

/* Create Virtual Table IEcoTaskScheduler1Lab */
IEcoTaskScheduler1VTbl g_x155C975395654F85B9AA27D5F377A79EVTbl_C761620F = {
    CEcoTaskScheduler1Lab_C761620F_QueryInterface,
    CEcoTaskScheduler1Lab_C761620F_AddRef,
    CEcoTaskScheduler1Lab_C761620F_Release,
    CEcoTaskScheduler1Lab_C761620F_Init,
    CEcoTaskScheduler1Lab_C761620F_InitWith,
    CEcoTaskScheduler1Lab_C761620F_NewTask,
    CEcoTaskScheduler1Lab_C761620F_DeleteTask,
    CEcoTaskScheduler1Lab_C761620F_SuspendTask,
    CEcoTaskScheduler1Lab_C761620F_ResumeTask,
    CEcoTaskScheduler1Lab_C761620F_RegisterInterrupt,
    CEcoTaskScheduler1Lab_C761620F_UnRegisterInterrupt,
    CEcoTaskScheduler1Lab_C761620F_Start,
    CEcoTaskScheduler1Lab_C761620F_Stop
};

/*
 *
 * <сводка>
 *   Функция Create
 * </сводка>
 *
 * <описание>
 *   Функция создания экземпляра
 * </описание>
 *
 */
int16_t ECOCALLMETHOD createCEcoTaskScheduler1Lab_C761620F(/* in */ IEcoUnknown* pIUnkSystem, /* in */ IEcoUnknown* pIUnkOuter, /* out */ IEcoTaskScheduler1Ptr_t* ppITaskScheduler) {
    int16_t result = -1;
    CEcoTaskScheduler1Lab_C761620F* pCMe = 0;

    /* Проверка указателей */
    if (ppITaskScheduler == 0) {
        return result;
    }

    /* Получение указателя на структуру компонента расположенной в области инициализированных данных */
    pCMe = &g_xCEcoTaskScheduler1Lab_C761620F;

    if (pCMe->m_cRef == 0) {
        /* Установка счетчика ссылок на компонент */
        pCMe->m_cRef = 1;

        /* Создание таблицы функций интерфейса IEcoTaskScheduler1 */
        pCMe->m_pVTblIScheduler = &g_x155C975395654F85B9AA27D5F377A79EVTbl_C761620F;

        result = 0;
    }

    /* Возврат указателя на интерфейс */
    *ppITaskScheduler = (IEcoTaskScheduler1*)pCMe;

    return result;
}

/*
 *
 * <сводка>
 *   Функция Delete
 * </сводка>
 *
 * <описание>
 *   Функция освобождения экземпляра
 * </описание>
 *
 */
void ECOCALLMETHOD deleteCEcoTaskScheduler1Lab_C761620F(/* in */ IEcoTaskScheduler1Ptr_t pITaskScheduler) {
    CEcoTaskScheduler1Lab_C761620F* pCMe = (CEcoTaskScheduler1Lab_C761620F*)pITaskScheduler;
    if (pCMe->m_pIArmTimer != 0) {
        pCMe->m_pIArmTimer->pVTbl->Release(pCMe->m_pIArmTimer);
        pCMe->m_pIArmTimer = 0;
    }
}
