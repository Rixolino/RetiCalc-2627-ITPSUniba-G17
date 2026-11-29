#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>

#if defined _WIN32
#include <winsock2.h>
typedef int socklen;
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define closesocket close
typedef int SOCKET;
#define INVALID_SOCKET (-1)
typedef socklen_t socklen;
#endif

/* Su Linux evita che send() su una connessione chiusa uccida il server (SIGPIPE) */
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define DEFAULT_PORT 5004
#define QLEN 6
#define QUIT_VALUE 100

void ErrorHandler(const char *errorMessage)
{
    printf("%s", errorMessage);
}

void ClearWinSock()
{
#if defined _WIN32
    WSACleanup();
#endif
}

/* Converte una stringa in numero di porta (1-65535); -1 se non valida */
static int parsePort(const char *s)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < 1 || v > 65535)
    {
        return -1;
    }
    return (int)v;
}

/* TCP e' un flusso di byte: send() puo' inviarne meno di quelli richiesti */
static int sendAll(SOCKET s, const char *buf, int len)
{
    int sent = 0;
    while (sent < len)
    {
        int r = send(s, buf + sent, len - sent, MSG_NOSIGNAL);
        if (r <= 0)
        {
            return -1;
        }
        sent += r;
    }
    return 0;
}

/* ...e recv() puo' restituirne meno: si ripete finche' non arrivano tutti */
static int recvExact(SOCKET s, char *buf, int len)
{
    int got = 0;
    while (got < len)
    {
        int r = recv(s, buf + got, len - got, 0);
        if (r <= 0)
        {
            return -1; /* errore o connessione chiusa */
        }
        got += r;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    /* PASSO 1: porta a scelta (argomento) oppure porta di default */
    int port = DEFAULT_PORT;
    if (argc > 1)
    {
        port = parsePort(argv[1]);
        if (port < 0)
        {
            printf("Numero di porta non valido: %s\n", argv[1]);
            return EXIT_FAILURE;
        }
    }

#if defined _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        ErrorHandler("Errore in WSAStartup()\n");
        return EXIT_FAILURE;
    }
#endif

    SOCKET serverSocket = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET)
    {
        ErrorHandler("Creazione della socket fallita\n");
        ClearWinSock();
        return EXIT_FAILURE;
    }

#if !defined _WIN32
    /* Permette di riavviare subito il server sulla stessa porta (Linux/macOS) */
    int opt = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family = AF_INET;
    sad.sin_addr.s_addr = htonl(INADDR_ANY);
    sad.sin_port = htons((unsigned short)port);

    if (bind(serverSocket, (struct sockaddr *)&sad, sizeof(sad)) < 0)
    {
        ErrorHandler("bind() fallita\n");
        closesocket(serverSocket);
        ClearWinSock();
        return EXIT_FAILURE;
    }

    if (listen(serverSocket, QLEN) < 0)
    {
        ErrorHandler("listen() fallita\n");
        closesocket(serverSocket);
        ClearWinSock();
        return EXIT_FAILURE;
    }

    printf("Server in ascolto sulla porta %d\n", port);

    /* PASSO 11: il server resta sempre in ascolto e serve un client alla volta */
    while (1)
    {
        struct sockaddr_in cad;
        socklen clientLen = sizeof(cad);
        SOCKET clientSocket = accept(serverSocket, (struct sockaddr *)&cad, &clientLen);
        if (clientSocket == INVALID_SOCKET)
        {
            ErrorHandler("accept() fallita\n");
            continue;
        }

        /* PASSO 4: messaggio con l'IP del client */
        printf("connesso con il client il cui nome IP: %s\n", inet_ntoa(cad.sin_addr));

        /* PASSO 5: invio di "connessione avvenuta".
           Le stringhe sono inviate con il terminatore '\0', che segna la fine del messaggio. */
        const char *welcome = "connessione avvenuta";
        if (sendAll(clientSocket, welcome, (int)strlen(welcome) + 1) != 0)
        {
            ErrorHandler("Invio del messaggio di benvenuto fallito\n");
            closesocket(clientSocket);
            continue;
        }

        /* PASSI 7-10, lato server */
        while (1)
        {
            /* PASSO 8: ricezione dei tre interi (12 byte in formato di rete) */
            uint32_t net[3];
            if (recvExact(clientSocket, (char *)net, (int)sizeof(net)) != 0)
            {
                printf("Client disconnesso\n");
                break;
            }
            int32_t n1 = (int32_t)ntohl(net[0]);
            int32_t n2 = (int32_t)ntohl(net[1]);
            int32_t n3 = (int32_t)ntohl(net[2]);

            /* long long: la somma di tre int a 32 bit non va in overflow */
            long long res = (long long)n1 + n2 - n3;
            printf("la somma di %d+%d-%d=%lld\n", (int)n1, (int)n2, (int)n3, res);

            /* PASSO 9: "QUIT" se res == 100, altrimenti il risultato */
            int quit = (res == QUIT_VALUE);
            char numStr[32];
            const char *reply;
            if (quit)
            {
                reply = "QUIT";
            }
            else
            {
                snprintf(numStr, sizeof(numStr), "%lld", res);
                reply = numStr;
            }

            if (sendAll(clientSocket, reply, (int)strlen(reply) + 1) != 0)
            {
                ErrorHandler("Invio della risposta fallito\n");
                break;
            }

            if (quit)
            {
                break; /* fine della conversazione con questo client */
            }
        }

        closesocket(clientSocket); /* chiude solo questo client, poi torna ad accept() */
    }
}