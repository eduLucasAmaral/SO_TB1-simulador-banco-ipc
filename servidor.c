#include <pthread.h> // pthreads
#include <stdio.h> // printf, scanf, fgets
#include <stdlib.h> // exit, rand
#include <string.h> // strlen, strcspn
#include <unistd.h> // getpid, write, read, close, unlink, usleep
#include <fcntl.h> // open, O_WRONLY, O_RDONLY
#include <sys/stat.h> // mkfifo
#include "banco.h" // Inclui a definição da struct Registro e as funções de manipulação do banco

// Estrutura para armazenar os registros do banco de dados em memória
Registro banco[MAX];
int total = 0;

// Mutex para proteger o acesso ao banco de dados e evitar condições de corrida
pthread_mutex_t mutex;

// Mutex para proteger o contador de threads
pthread_mutex_t mutex_contador;
int contador_threads = 0; // Contador de threads para dar IDs únicos

// Função para salvar os registros do banco de dados em um arquivo de texto
void salvar(){
    FILE *f = fopen("banco.txt", "w");
    if(!f){
        perror("Erro ao salvar");
        return;
    }

    for(int i = 0; i < total; i++){
        fprintf(f, "%d %s\n", banco[i].id, banco[i].nome);
    }

    fclose(f);
}

// Função para carregar os registros do banco de dados a partir de um arquivo de texto
void carregar(){
    FILE *f = fopen("banco.txt", "r");
    if(!f) return;

    while(fscanf(f, "%d %s", &banco[total].id, banco[total].nome) != EOF){
        if(total < MAX) total++;
    }

    fclose(f);
}

// Função para verificar se um ID já existe no banco de dados, retornando a posição do registro ou -1 se não encontrado
int existe_id(int id){
    for(int i = 0; i < total; i++){
        if(banco[i].id == id) return i;
    }
    return -1;
}

// Função para processar as requisições recebidas do cliente, executando as operações de INSERT, SELECT, UPDATE e DELETE
void* processar(void* arg){
    char* req = (char*)arg; // Converte o argumento para uma string contendo a requisição do cliente

    // Atribui um número único para cada thread
    pthread_mutex_lock(&mutex_contador);
    int id_thread_local = ++contador_threads;
    pthread_mutex_unlock(&mutex_contador);

    // Imprime a requisição recebida
    printf("\n[THREAD %d] Recebido: %s\n", id_thread_local, req);

    // Pequeno delay para evidenciar concorrência (debug)
    usleep(200000);

    // Verifica o tipo de comando recebido e executa a operação correspondente no banco de dados
    if(strncmp(req, "INSERT", 6) == 0){
        int id;
        char nome[50];

        if(sscanf(req, "INSERT %d %s", &id, nome) == 2){

            pthread_mutex_lock(&mutex); // Entra na seção crítica

            // Imprime mensagem de seção crítica
            printf("[THREAD %d] >>> SEÇÃO CRÍTICA <<<\n", id_thread_local);

            if(total >= MAX){
                printf("[ERRO] Banco cheio!\n");
            }
            else if(existe_id(id) != -1){
                printf("[ERRO] ID %d já existe\n", id);
            }
            else{
                banco[total].id = id;
                strcpy(banco[total].nome, nome);
                total++;

                printf("[INSERT] %d %s (total=%d)\n", id, nome, total);
                salvar();
            }

            printf("[THREAD %d] Saindo da seção crítica\n", id_thread_local);
            pthread_mutex_unlock(&mutex); // Sai da seção crítica
        }
    }

    else if(strncmp(req, "SELECT", 6) == 0){
        int id;

        if(sscanf(req, "SELECT %d", &id) == 1){

            pthread_mutex_lock(&mutex); // Entra na seção crítica
            printf("[THREAD %d] >>> SEÇÃO CRÍTICA <<<\n", id_thread_local);

            int pos = existe_id(id);
            if(pos != -1){
                printf("[SELECT] %d %s\n", banco[pos].id, banco[pos].nome);
            } else {
                printf("[SELECT] ID %d não encontrado\n", id);
            }

            printf("[THREAD %d] Saindo da seção crítica\n", id_thread_local);
            pthread_mutex_unlock(&mutex); // Sai da seção crítica
        }
    }

    else if(strncmp(req, "DELETE", 6) == 0){
        int id;

        if(sscanf(req, "DELETE %d", &id) == 1){

            pthread_mutex_lock(&mutex); // Entra na seção crítica
            printf("[THREAD %d] >>> SEÇÃO CRÍTICA <<<\n", id_thread_local);

            int pos = existe_id(id);
            if(pos != -1){
                banco[pos] = banco[total - 1];
                total--;
                printf("[DELETE] %d removido\n", id);
                salvar();
            } else {
                printf("[ERRO] ID %d não encontrado\n", id);
            }

            printf("[THREAD %d] Saindo da seção crítica\n", id_thread_local);
            pthread_mutex_unlock(&mutex); // Sai da seção crítica
        }
    }

    else if(strncmp(req, "UPDATE", 6) == 0){
        int id;
        char nome[50];

        if(sscanf(req, "UPDATE %d %s", &id, nome) == 2){

            pthread_mutex_lock(&mutex); // Entra na seção crítica
            printf("[THREAD %d] >>> SEÇÃO CRÍTICA <<<\n", id_thread_local);

            int pos = existe_id(id);
            if(pos != -1){
                strcpy(banco[pos].nome, nome);
                printf("[UPDATE] %d -> %s\n", id, nome);
                salvar();
            } else {
                printf("[ERRO] ID %d não encontrado\n", id);
            }

            printf("[THREAD %d] Saindo da seção crítica\n", id_thread_local);
            pthread_mutex_unlock(&mutex); // Sai da seção crítica
        }
    }

    else{
        printf("[ERRO] Comando inválido\n");
    }

    free(req); // Libera memória
    pthread_exit(NULL); // Encerra a thread
}

int main(){
    int fd; // Descritor do pipe

    // Cria pipe nomeado
    mkfifo("meu_pipe", 0666);

    // Abre pipe para leitura
    fd = open("meu_pipe", O_RDONLY);
    if(fd < 0){
        perror("Erro ao abrir pipe");
        return 1;
    }

    // Inicializa mutex
    pthread_mutex_init(&mutex, NULL);
    pthread_mutex_init(&mutex_contador, NULL);

    carregar(); // Carrega banco existente

    printf("[SERVIDOR] Aguardando requisições...\n");

    char buffer[100]; // Buffer de leitura

    while(1){
        int bytes = read(fd, buffer, sizeof(buffer) - 1);

        if(bytes > 0){
            buffer[bytes] = '\0';
            char *linha = strtok(buffer, "\n");

            while(linha != NULL){
                pthread_t t;
                char* req = strdup(linha);

                pthread_create(&t, NULL, processar, req);
                pthread_detach(t);

                linha = strtok(NULL, "\n");
            }
        }
    }

    close(fd);
    pthread_mutex_destroy(&mutex);
    pthread_mutex_destroy(&mutex_contador);
    return 0;
}