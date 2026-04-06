#include <stdio.h> // para printf, perror
#include <stdlib.h> // para exit
#include <string.h> // para strlen, strncmp
#include <unistd.h> // para write, close
#include <fcntl.h> // para open

// Cliente para enviar comandos ao servidor via pipe nomeado
int main(){
    int fd = open("meu_pipe", O_WRONLY); // abre o pipe para escrita

    if(fd < 0){
        perror("Erro ao abrir pipe");
        return 1;
    }

    char comando[100]; // buffer para ler o comando do usuário

    // Instruções para o usuário
    printf("Digite comandos (INSERT, SELECT, DELETE, UPDATE)\n");
    printf("Ex: INSERT 1 Carlos\n");
    printf("Digite EXIT para sair\n");

    // Loop para ler comandos do usuário e enviar ao servidor
    while(1){
        printf("> ");
        fgets(comando, sizeof(comando), stdin);

        // Remove o '\n' final do fgets
        comando[strcspn(comando, "\n")] = '\0';

        if(strncmp(comando, "EXIT", 4) == 0){
            break;
        }

        // Adiciona o '\n' manualmente ao enviar para garantir que o servidor leia corretamente
        char envio[120];
        snprintf(envio, sizeof(envio), "%s\n", comando);

        // Envia o comando para o servidor
        write(fd, envio, strlen(envio));
    }

    // Fecha o pipe antes de sair
    close(fd);
    return 0;
}