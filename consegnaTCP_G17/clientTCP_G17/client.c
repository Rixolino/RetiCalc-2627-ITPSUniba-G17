#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>

#if defined _WIN32
#include <winsock.h>
#else
#define closesocket close
#include <netinet/in.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define closesocket close
typedef int SOCKET;
#define INVALID_SOCKET(-1)
#endif

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif 

#define BUFFERSIZE 512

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

/*Legge una riga  da tastiera.Restituisce -1 a fine input (EOF).
Una rioga troppo lunga viene scartata (line diventa vuota e quindi non valida).*/

static int readLine(const char *prompt, char *line, int size) {
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(line, size, stdin) == NULL) {
        return -1;
    }
    size_t len = strlen(line);
    if (len == (size_t)(size-1) && line[len-1] != '\n') {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {
        }
        line[0] = '\0';
    }
    return 0;
}

static int parseNumber(const char *line, long long min, long long max, long long *result) {
    char *end;
    errno = 0;
    long long value = strtoll(line, &end, 10);
    if (end == line || errno != 0) {
        return -1;
    }
    while (*end == ' ' || *end == '\t' || *end == '\n') {
        end++;
    }
    if (*end != '\0' || value < min || value > max) {
        return -1;
    }
    *result = value;
    return 0;
}

static int askNumber(const char *prompt,long long min, long long max ,long long *result) {
    char line[64];
    while (1) {
        if (readLine(prompt, line, sizeof(line)) == -1) {
            return -1;
        }
        if (parseNumber(line, min, max, result) == 0) {
            return 0;
        }
        printf("Input non valido. Inserire un numero tra %lld e %lld.\n", min, max);
    }
}

/* Chiede l'IP finche' non e' valido; address deve avere almeno 16 byte */
static int askIP(char *address)
{
    char line[64];
    while (1)
    {
        if (readLine("Inserisci l'indirizzo IP del server: ", line, (int)sizeof(line)) != 0)
        {
            return -1;
        }
        const char *tok = line + strspn(line, " \t");
        size_t n = strcspn(tok, " \t\r\n");
        const char *rest = tok + n;
        while (*rest == ' ' || *rest == '\t' || *rest == '\r' || *rest == '\n')
        {
            rest++;
        }
        if (n > 0 && n <= 15 && *rest == '\0')
        {
            memcpy(address, tok, n);
            address[n] = '\0';
            if (inet_addr(address) != INADDR_NONE)
            {
                return 0;
            }
        }
        printf("Indirizzo IP non valido, riprova.\n");
    }
}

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

/* Riceve una stringa terminata da '\0' (il server la invia con il terminatore) */
static int recvString(SOCKET s, char *buf, int size)
{
    int i = 0;
    while (i < size)
    {
        int r = recv(s, &buf[i], 1, 0);
        if (r <= 0)
        {
            return -1; /* errore o connessione chiusa */
        }
        if (buf[i] == '\0')
        {
            return i;
        }
        i++;
    }
    return -1; /* stringa troppo lunga */
}

int main(void)
{
#if defined _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        ErrorHandler("Errore in WSAStartup()\n");
        return EXIT_FAILURE;
    }
#endif

    // Passo 2: legge IP e porta da tastier
    char address[16];
    long long port;
    if (askIP(address) != 0 || askNumber("Inserisci il numero di porta (1-65535): ", 1, 65535, &port) != 0)
    {
        ErrorHandler("Errore nella lettura dell'IP\n");
        ClearWinSock();
        return EXIT_FAILURE;
    }

    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family = AF_INET;
    sad.sin_port = htons(port);
    sad.sin_addr.s_addr = inet_addr(address);
    SOCKET clientSocket = socket(PF_INET, SOCK_STREAM, IPPROTO_TCP);
     if (clientSocket == INVALID_SOCKET)
    {
        ErrorHandler("Creazione della socket fallita\n");
        ClearWinSock();
        return EXIT_FAILURE;
    }


    // Passo 3: richiesta connessione
    if (connect(clientSocket, (struct sockaddr *)&sad, sizeof(sad)) < 0)
    {
        ErrorHandler("Connessione al server fallita\n");
        closesocket(clientSocket);
        ClearWinSock();
        return EXIT_FAILURE;
    }

    printf("Connessione avvenuta con successo\n");

    // Passo 6: ricezione e stampa
    char buf[BUFFERSIZE];
    if (recvString(clientSocket, buf, BUFFERSIZE) < 0)
    {
        ErrorHandler("Ricezione fallita o connessione chiusa dal server\n");
        closesocket(clientSocket);
        ClearWinSock();
        return EXIT_FAILURE;
    }
    printf("%s\n", buf);
    int status = EXIT_SUCCESS;
    while (1)
    
    {
       /* PASSO 7: lettura di n1, n2, n3 e invio al server (3 x 32 bit in formato di rete) */
        const char *prompts[3] = {"Inserisci n1: ", "Inserisci n2: ", "Inserisci n3: "};
        uint32_t net[3];
        int inputEnded = 0;
        for (int i = 0; i < 3; i++)
        {
            long long v;
            if (askNumber(prompts[i], INT32_MIN, INT32_MAX, &v) != 0)
            {
                inputEnded = 1;
                break;
            }
            net[i] = htonl((uint32_t)(int32_t)v);
        }
        if (inputEnded)
        {
            printf("Input terminato, chiudo la connessione.\n");
            break;
        }

        if (sendAll(clientSocket, (const char *)net, (int)sizeof(net)) != 0)
        {
            ErrorHandler("Invio fallito\n");
            status = EXIT_FAILURE;
            break;
        }

        /* PASSO 10: ricezione della stringa e stampa */
        if (recvString(clientSocket, buf, BUFFERSIZE) < 0)
        {
            ErrorHandler("Ricezione fallita o connessione chiusa dal server\n");
            status = EXIT_FAILURE;
            break;
        }
        printf("Server: %s\n", buf);

        if (strcmp(buf, "QUIT") == 0)
        {
            break;
        }
        printf("Risultato: %s\n", buf); 
    }

    closesocket(clientSocket);
    ClearWinSock();
    return status;
}
