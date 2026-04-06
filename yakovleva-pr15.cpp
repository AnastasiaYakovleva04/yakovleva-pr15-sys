#define WIN32_LEAN_AND_MEAN
#include <iostream>
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <string.h>

#pragma comment(lib, "Ws2_32.lib")

#define DEFAULT_PORT "27015"
#define DEFAULT_BUFLEN 512
#define MAX_CLIENTS 256

using namespace std;

struct ClientInfo {
    SOCKET socket;
    char name[64];
    bool active;
};

ClientInfo clients[MAX_CLIENTS];
int clientCount = 0;
HANDLE hMutex;

void SendMessage(SOCKET senderSocket, const char* senderName, const char* message, bool isSystemMessage = false) {
    char formatted[DEFAULT_BUFLEN];

    if (isSystemMessage)
        sprintf_s(formatted, "[SERVER]: %s %s", senderName, message);
    else 
        sprintf_s(formatted, "[%s]: %s", senderName, message);

    WaitForSingleObject(hMutex, INFINITE);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].socket != senderSocket)
            send(clients[i].socket, formatted, (int)strlen(formatted), 0);
    }
    ReleaseMutex(hMutex);
}

DWORD WINAPI ClientThread(LPVOID lpParam) {
    SOCKET clientSocket = (SOCKET)lpParam;
    char recvbuf[DEFAULT_BUFLEN];
    char clientName[64] = { 0 };

    int bytesReceived = recv(clientSocket, clientName, 63, 0);
    if (bytesReceived <= 0) {
        closesocket(clientSocket);
        return 0;
    }
    clientName[bytesReceived] = '\0';

    WaitForSingleObject(hMutex, INFINITE);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!clients[i].active) {
            clients[i].socket = clientSocket;
            strcpy_s(clients[i].name, clientName);
            clients[i].active = true;
            clientCount++;
            break;
        }
    }
    ReleaseMutex(hMutex);
    cout << clientName << " подключился\n" << endl;
    SendMessage(clientSocket, clientName, "подключился", true);

    while (true) {
        int iResult = recv(clientSocket, recvbuf, DEFAULT_BUFLEN, 0);
        if (iResult <= 0) {
            cout << clientName << " отключился\n" << endl;
            break;
        }

        recvbuf[iResult] = '\0';
        if (recvbuf[0] == '/') {
            if (strcmp(recvbuf, "/exit") == 0) {
                cout << clientName << " отключился\n" << endl;
                break;
            }
            if (strcmp(recvbuf, "/users") == 0) {
                char userList[512] = "активные пользователи: ";
                WaitForSingleObject(hMutex, INFINITE);
                for (int i = 0; i < MAX_CLIENTS; i++) {
                    if (clients[i].active) {
                        strcat_s(userList, clients[i].name);
                        strcat_s(userList, ", ");
                    }
                }
                ReleaseMutex(hMutex);
                userList[strlen(userList) - 2] = '\0';
                send(clientSocket, userList, (int)strlen(userList), 0);
            }
            else 
                send(clientSocket, "неизвестная команда. доступные: /exit, /users", 128, 0);
            continue;
        }
        printf("[%s]: %s\n", clientName, recvbuf);
        SendMessage(clientSocket, clientName, recvbuf, false);
    }

    WaitForSingleObject(hMutex, INFINITE);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].socket == clientSocket) {
            clients[i].active = false;
            clientCount--;
            break;
        }
    }
    ReleaseMutex(hMutex);
    SendMessage(clientSocket, clientName, " отключился", true);

    closesocket(clientSocket);
    return 0;
}

int main()
{
    setlocale(0, "rus");
    hMutex = CreateMutex(NULL, FALSE, NULL);

    WSADATA wsaData;
    int iResult;
    iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (iResult != 0) {
        printf("WSAStartup failed: %d\n", iResult);
        return 1;
    }

    struct addrinfo* result = NULL, * ptr = NULL, hints;
    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;
    iResult = getaddrinfo(NULL, DEFAULT_PORT, &hints, &result);
    if (iResult != 0) {
        printf("getaddrinfo failed: %d\n", iResult);
        WSACleanup();
        return 1;
    }

    SOCKET ListenSocket = INVALID_SOCKET;
    ListenSocket = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (ListenSocket == INVALID_SOCKET) {
        printf("Error at socket(): %ld\n", WSAGetLastError());
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }

    iResult = bind(ListenSocket, result->ai_addr, (int)result->ai_addrlen);
    if (iResult == SOCKET_ERROR) {
        printf("bind failed with error: %d\n", WSAGetLastError());
        freeaddrinfo(result);
        closesocket(ListenSocket);
        WSACleanup();
        return 1;
    }
    freeaddrinfo(result);

    if (listen(ListenSocket, SOMAXCONN) == SOCKET_ERROR) {
        printf("Listen failed with error: %ld\n", WSAGetLastError());
        closesocket(ListenSocket);
        WSACleanup();
        return 1;
    }

    SOCKET ClientSocket;
    while (true) {

        ClientSocket = INVALID_SOCKET;
        ClientSocket = accept(ListenSocket, NULL, NULL);
        if (ClientSocket == INVALID_SOCKET) {
            printf("accept failed: %d\n", WSAGetLastError());
            continue;
        }

        printf("новый клиент подключился\n");
        HANDLE hThread = CreateThread(NULL, 0, ClientThread, (LPVOID)ClientSocket, 0, NULL);
        CloseHandle(hThread);
    }
    

    return 0;
}