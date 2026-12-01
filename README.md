# Consegna TCP - Gruppo G17

Componenti: Simone Risola, Grazia Roberta Savino, Francesco Vino

- Sistema operativo: Windows
- Editor: Visual Studio Code (con Live Share)
- Compilatore: GCC (MinGW-w64)

## Compilazione

Server (da `serverTCP_G17`):
    gcc -Wall -Wextra server.c -o server.exe -lws2_32

Client (da `clientTCP_G17`):
    gcc -Wall -Wextra client.c -o client.exe -lws2_32

## Esecuzione

1. Avviare il server: `.\server.exe [porta]` (porta di default: 5004)
2. Avviare il client: `.\client.exe`, poi inserire IP e porta del server
3. Inserire i tre interi n1, n2, n3 quando richiesto. Il client termina quando il server risponde "QUIT" (n1+n2-n3 = 100)
