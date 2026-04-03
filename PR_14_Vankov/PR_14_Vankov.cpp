#include <iostream>
#include <Windows.h>
#include <ctime>
using namespace std;

#define MAX_CLIENTS 20
#define CLUB_CAPACITY 4

struct ClientRecord {
    DWORD threadId; // Идентификатор потока
    DWORD arriveTick; // Время прихода посетителя
    DWORD startTick; // Время начала обслуживания
    DWORD endTick; // Время завершения обслуживания
    BOOL served; // Был ли обслужен
    BOOL timeout; // Ушел ли по таймауту
};

struct ClubState {
    ClientRecord clients[MAX_CLIENTS]; // Информация о посетителях
    LONG currentVisitors; // Текущее число занятых мест
    LONG maxVisitors; // Максимум одновременно занятых мест
    LONG servedCount; // Количество обслуженных посетителей
    LONG timeoutCount; // Количество ушедших по таймауту
};

HANDLE hSemaphore;
ClubState state = { 0 };

DWORD totalWaitTime = 0;
int waitCount = 0;

DWORD totalServiceTime = 0;
int serviceCount = 0;

CRITICAL_SECTION cs;
bool clientsFinished = FALSE;

DWORD WINAPI ClientThread(LPVOID lpParam) {
    int indx = (int)(INT_PTR)lpParam;

    state.clients[indx].arriveTick = GetTickCount();
    state.clients[indx].threadId = GetCurrentThreadId();
    state.clients[indx].served = FALSE;
    state.clients[indx].timeout = FALSE;
    state.clients[indx].startTick = 0;
    state.clients[indx].endTick = 0;

    DWORD waitResult = WaitForSingleObject(hSemaphore, 3000);

    if (waitResult == WAIT_OBJECT_0) {
        DWORD waitTime = GetTickCount() - state.clients[indx].arriveTick;
        totalWaitTime += waitTime;
        waitCount++;

        state.clients[indx].startTick = GetTickCount();
        state.clients[indx].served = TRUE;
        state.currentVisitors++;

        if (state.currentVisitors > state.maxVisitors) {
            state.maxVisitors = state.currentVisitors;
        }

        int workTime;

        EnterCriticalSection(&cs);
        workTime = rand() % 3001 + 2000;
        LeaveCriticalSection(&cs);

        Sleep(workTime);

        state.clients[indx].endTick = GetTickCount();
        EnterCriticalSection(&cs);
        state.currentVisitors--;
        state.servedCount++;
        LeaveCriticalSection(&cs);

        DWORD serviceTime = state.clients[indx].endTick - state.clients[indx].startTick;
        totalServiceTime += serviceTime;
        serviceCount++;

        ReleaseSemaphore(hSemaphore, 1, 0);
    }
    else {
        state.clients[indx].timeout = TRUE;
        state.clients[indx].endTick = GetTickCount();
        EnterCriticalSection(&cs);
        state.timeoutCount++;
        LeaveCriticalSection(&cs);
    }

    return 0;
}

DWORD WINAPI ObserverThread(LPVOID lpParam) {
    while (!clientsFinished) {
        Sleep(500);

        EnterCriticalSection(&cs);

        system("cls");

        cout << "Занято мест. " << state.currentVisitors << endl;
        cout << "Обслужено посетителей: " << state.servedCount << endl;
        cout << "Ушли по таймауту: " << state.timeoutCount << endl;

        LeaveCriticalSection(&cs);
    }

    return 0;
}

int main() {
    srand((unsigned int)time(NULL));
    setlocale(LC_ALL, "russian");

    InitializeCriticalSection(&cs);

    hSemaphore = CreateSemaphore(NULL, CLUB_CAPACITY, CLUB_CAPACITY, NULL);

    HANDLE clientHandlers[20];
    HANDLE hObserver;

    for (int i = 0; i < 8; i++) {
        clientHandlers[i] = CreateThread(NULL, 0, ClientThread, (LPVOID)(INT_PTR)i, 0, NULL);
        SetThreadPriority(clientHandlers[i], THREAD_PRIORITY_NORMAL);
    }

    for (int i = 8; i < 16; i++) {
        clientHandlers[i] = CreateThread(NULL, 0, ClientThread, (LPVOID)(INT_PTR)i, 0, NULL);
        SetThreadPriority(clientHandlers[i], THREAD_PRIORITY_BELOW_NORMAL);
    }

    for (int i = 16; i < 20; i++) {
        clientHandlers[i] = CreateThread(NULL, 0, ClientThread, (LPVOID)(INT_PTR)i, 0, NULL);
        SetThreadPriority(clientHandlers[i], THREAD_PRIORITY_HIGHEST);
    }

    hObserver = CreateThread(NULL, 0, ObserverThread, NULL, 0, NULL);
    SetThreadPriority(hObserver, THREAD_PRIORITY_LOWEST);

    WaitForMultipleObjects(20, clientHandlers, TRUE, INFINITE);

    clientsFinished = TRUE;

    WaitForSingleObject(hObserver, INFINITE);

    system("cls");

    cout << "Максимум занятых мест: " << state.maxVisitors << endl;

    double avgWaitTime = 0;
    double avgServiceTime = 0;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (state.clients[i].startTick > 0) {
            avgWaitTime += (state.clients[i].startTick - state.clients[i].arriveTick) / 1000.0;
            avgServiceTime += (state.clients[i].endTick - state.clients[i].startTick) / 1000.0;
        }
        else if (state.clients[i].timeout) {
            cout << "Посетитель, ушедший по таймауту: " << i + 1 << endl;
            avgWaitTime += 3.0;
        }
    }

    cout << "Среднее время ожидания: " << avgWaitTime / MAX_CLIENTS << endl;

    if (state.servedCount > 0) {
        cout << "Среднее время обслуживания: " << avgServiceTime / state.servedCount << endl;
    }
    else {
        cout << "Среднее время обслуживания: 0" << endl;
    }

    for (int i = 0; i < 20; i++) {
        CloseHandle(clientHandlers[i]);
    }

    CloseHandle(hObserver);
    CloseHandle(hSemaphore);
    DeleteCriticalSection(&cs);

    return 0;
}