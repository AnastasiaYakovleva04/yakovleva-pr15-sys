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

SOCKET ConnectSocket;
bool connected = true;

using namespace std;

DWORD WINAPI ReceiveThread(LPVOID lpParam) {
    char recvbuf[DEFAULT_BUFLEN];
    while (connected) {
        int iResult = recv(ConnectSocket, recvbuf, DEFAULT_BUFLEN, 0);
        if (iResult > 0) {
            recvbuf[iResult] = '\0';
            cout << recvbuf << endl; 
        }
        else if (iResult == 0) {
            cout << "Соединение с сервером разорвано" << endl;
            break;
        }
        else
            break;
    }
    return 0;
}

int main(int argc, char* argv[])
{
    setlocale(0, "rus");

    WSADATA wsaData;
    int iResult;
    iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (iResult != 0) {
        printf("WSAStartup failed: %d\n", iResult);
        return 1;
    }

    struct addrinfo* result = NULL,
        *ptr = NULL,
        hints;
    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    iResult = getaddrinfo(argv[1], DEFAULT_PORT, &hints, &result);
    if (iResult != 0) {
        printf("getaddrinfo failed: %d\n", iResult);
        WSACleanup();
        return 1;
    }

    ConnectSocket = INVALID_SOCKET;
    ptr = result;
    ConnectSocket = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
    if (ConnectSocket == INVALID_SOCKET) {
        printf("Error at socket(): %ld\n", WSAGetLastError());
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }

    iResult = connect(ConnectSocket, ptr->ai_addr, (int)ptr->ai_addrlen);
    if (iResult == SOCKET_ERROR) {
        closesocket(ConnectSocket);
        ConnectSocket = INVALID_SOCKET;
    }
    
    char name[64];
    cout << "введите имя: ";
    cin.ignore();
    cin.getline(name, 63);

    iResult = send(ConnectSocket, name, (int)strlen(name), 0);
    if (iResult == SOCKET_ERROR) {
        printf("send failed: %d\n", WSAGetLastError());
        closesocket(ConnectSocket); WSACleanup();
        return 1;
    }

    HANDLE hRecieveThread = CreateThread(NULL, 0, ReceiveThread, NULL, 0, NULL);
    char sendbuf[DEFAULT_BUFLEN];

    while (true) {
        cin >> sendbuf;
        if (strcmp(sendbuf, "/exit") == 0) {
            connected = false;
            break;
        }

        send(ConnectSocket, sendbuf, (int)strlen(sendbuf), 0);
    }
    shutdown(ConnectSocket, SD_SEND);
    closesocket(ConnectSocket);
    WSACleanup();

    return 0;
}
