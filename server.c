/*
 * Copyright (C) 2025 Eliázaro Ferreira
 *
 * Este programa é software livre: você pode redistribuí-lo e/ou
 * modificá-lo sob os termos da Licença Pública Geral GNU
 * conforme publicada pela Free Software Foundation, seja a
 * versão 3 da Licença ou (a seu critério) qualquer versão
 * posterior.
 *
 * Este programa é distribuído na esperança de que seja útil,
 * mas SEM NENHUMA GARANTIA; sem mesmo a garantia implícita de
 * COMERCIALIZAÇÃO ou de ADEQUAÇÃO A UM FIM ESPECÍFICO.
 * Consulte a Licença Pública Geral GNU para obter mais detalhes.
 *
 * Você deve ter recebido uma cópia da Licença Pública Geral GNU
 * junto com este programa. Se não, veja <http://www.gnu.org/licenses/>.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>
#include <pthread.h>

#define SERVER_PORT 5050
#define BUFFER_SIZE 4096
#define BACKLOG 5 // Número máximo de conexões pendentes

// Envia resposta HTTP 
void enviaResposta(int sock, const char *status, const char *content_type, const char *body, long content_length) {
    char header[BUFFER_SIZE];

    // Monta o cabeçalho HTTP
    snprintf(header, BUFFER_SIZE,
             "HTTP/1.0 %s\r\n"
             "Content-Type: %s\r\n"
             "Content-Length: %ld\r\n"
             "\r\n", 
             status, content_type, content_length);

    send(sock, header, strlen(header), 0);
    if (content_length > 0) {
        send(sock, body, content_length, 0);
    }
}

// Lista o conteúdo do diretório e gera um HTML
char *geraLista(const char *dir_path, size_t *length) {
    DIR *d;
    struct dirent *dir;
    char *html_buffer = NULL;
    size_t current_size = 0;
    
    // Alocação inicial
    html_buffer = (char *)malloc(BUFFER_SIZE);
    if (!html_buffer){
        return NULL;
    }

    // Início do HTML
    current_size += snprintf(html_buffer + current_size, BUFFER_SIZE - current_size, 
                             "<html><head><title>Index of %s</title></head><body><h1>Index of %s</h1><ul>", dir_path, dir_path);

    d = opendir(dir_path);
    if (d) {
        while ((dir = readdir(d)) != NULL) {
            // Adiciona link para o arquivo/diretório
            current_size += snprintf(html_buffer + current_size, BUFFER_SIZE - current_size, "<li><a href=\"%s\">%s</a></li>", dir->d_name, dir->d_name);
        }
        closedir(d);
    } else {
        // Erro ao abrir o diretório
        current_size += snprintf(html_buffer + current_size, BUFFER_SIZE - current_size, "<li>ERRO: Nao foi possivel abrir o diretorio.</li>");
    }
    
    current_size += snprintf(html_buffer + current_size, BUFFER_SIZE - current_size, "</ul></body></html>\n\n");
    
    *length = current_size;
    return html_buffer;
}

// Retorna o tipo de arquivo
const char *getTipoArquivo(const char *file_path) {
    const char *ext = strrchr(file_path, '.');
    if (!ext) return "application/octet-stream"; // Padrão para arquivos sem extensão

    if (strcmp(ext, ".html") == 0 || strcmp(ext, ".htm") == 0) return "text/html";
    if (strcmp(ext, ".css") == 0) return "text/css";
    if (strcmp(ext, ".js") == 0) return "application/javascript";
    if (strcmp(ext, ".jpg") == 0 || strcmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcmp(ext, ".png") == 0) return "image/png";
    if (strcmp(ext, ".gif") == 0) return "image/gif";
    if (strcmp(ext, ".ico") == 0) return "image/x-icon";
    if (strcmp(ext, ".json") == 0) return "application/json";
    if (strcmp(ext, ".pdf") == 0) return "application/pdf";
    if (strcmp(ext, ".txt") == 0) return "text/plain";
    
    return "application/octet-stream";
}


void *handle_client(void *socket_desc) {

    // Desrreferencia o socket
    int client_socket = *(int*)socket_desc;
    
    const char *base_dir = (const char *)getenv("WEB_ROOT"); // Pega o dir base

    char request_buffer[BUFFER_SIZE];
    char file_path[BUFFER_SIZE];
    
    // Garante que a variável de ambiente foi lida
    if (base_dir == NULL) {
        perror("ERRO CRITICO: WEB_ROOT nao definida para a thread");
        enviaResposta(client_socket, "500 Internal Server Error", "text/html", "<h1>500 Internal Error</h1>", 26);
        
        // Libera e sai
        free(socket_desc);
        close(client_socket);
        printf("[Thread %lu] Conexão encerrada (Erro config).\n", pthread_self());
        return NULL;
    }

    // Recebe a requisição do cliente
    int bytes_read = recv(client_socket, request_buffer, BUFFER_SIZE - 1, 0);
    if (bytes_read <= 0) {
        // Erro ou conexão fechada pelo cliente
        free(socket_desc);
        close(client_socket);
        // printf("[Thread %lu] Conexão encerrada (bytes_read <= 0).\n", pthread_self()); // Log removido
        return NULL;
    }
    
    request_buffer[bytes_read] = '\0';
    char *saveptr; // Requisito de segurança para strtok_r
    
    // Parsing da requisição HTTP
    char *method = strtok_r(request_buffer, " ", &saveptr);
    char *path_requested = strtok_r(NULL, " ", &saveptr);

    // Garante que a requisição é válida
    if (method == NULL || path_requested == NULL || strcmp(method, "GET") != 0) {
        enviaResposta(client_socket, "400 Bad Request", "text/html", "<h1>400 Bad Request</h1>", 25);
        free(socket_desc);
        close(client_socket);
        return NULL;
    } 
    
    // Bloqueia o ataque de Directory Traversal
    if (strstr(path_requested, "..") != NULL) {
        enviaResposta(client_socket, "403 Forbidden", "text/html", "<h1>403 Forbidden</h1>", 22);
        free(socket_desc);
        close(client_socket);
        printf("[Thread %lu] Conexão encerrada.\n", pthread_self());
        return NULL;
}

    // Se passou por todas as verificações, o processamento é seguro
    printf("[Thread %lu] Requisição GET: %s\n", pthread_self(), path_requested);
    
    // Construção do caminho absoluto
    snprintf(file_path, BUFFER_SIZE, "%s%s", base_dir, path_requested);
    
    // Verifica se é um diretório e tenta servir index.html
    struct stat file_stat;
    
    // Serve HTML se for o diretório base
    if (file_path[strlen(file_path)-1] == '/') {
        char index_path[BUFFER_SIZE + 20]; 
        snprintf(index_path, sizeof(index_path), "%sindex.html", file_path);
        
        if (stat(index_path, &file_stat) == 0 && S_ISREG(file_stat.st_mode)) {
            strcpy(file_path, index_path);
        }
    }
        // Verifica se o arquivo ou diretório existe
    if (stat(file_path, &file_stat) == 0) {
        if (S_ISREG(file_stat.st_mode)) {
            FILE *file = fopen(file_path, "rb");
            const char *content_type = getTipoArquivo(file_path);
            // Serve o arquivo se puder abrir
            if (file) {
                enviaResposta(client_socket, "200 OK", content_type, NULL, file_stat.st_size);
                
                size_t read_bytes;
                while ((read_bytes = fread(request_buffer, 1, BUFFER_SIZE, file)) > 0) {
                    send(client_socket, request_buffer, read_bytes, 0);
                }
                fclose(file);
            } else {
                enviaResposta(client_socket, "403 Forbidden", "text/html", "<h1>403 Forbidden</h1>", 22);
            }
        // Gera lista se for diretório e não tiver index.html
        } else if (S_ISDIR(file_stat.st_mode)) {
            size_t html_len;
            char *html = geraLista(file_path, &html_len);
            if (html) {
                enviaResposta(client_socket, "200 OK", "text/html", html, html_len);
                free(html);
            } else {
                enviaResposta(client_socket, "500 Internal Server Error", "text/html", "<h1>500 Internal Error</h1>", 26);
            }
        }
    } else {
        enviaResposta(client_socket, "404 Not Found", "text/html", "<h1>404 Not Found</h1>", 20);
    }

    // Libera o socket específico da thread
    free(socket_desc);
    close(client_socket);
    printf("[Thread %lu] Conexão encerrada.\n", pthread_self());
    return NULL;
}

int main(int argc, char *argv[]) {
    // Verifica e armazena o diretório base
    if (argc != 2) {
        fprintf(stderr, "Uso: %s <diretorio_base>\n", argv[0]);
        return 1;
    }
    const char *base_dir = argv[1];

    // Configura o diretório base como uma variável de ambiente para que as threads acessem
    if (setenv("WEB_ROOT", base_dir, 1) != 0) {
        perror("Erro ao definir variavel de ambiente WEB_ROOT");
        return 1;
    }
    
    // Código de inicialização do socket (bind e listen)
    int server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    
    server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) { perror("Erro ao criar o socket"); 
        return 2; }

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(SERVER_PORT);

    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Erro ao ligar o socket (bind)"); close(server_socket); 
        return 3;
    }

    if (listen(server_socket, BACKLOG) < 0) {
        perror("Erro em listen"); close(server_socket); 
        return 4;
    }
    
    printf("Servidor HTTP rodando na porta %d. Servindo: %s\n", SERVER_PORT, base_dir);
    
    // Loop principal de aceitação
    while (1) {
        // Aceita a nova conexão
        client_socket = accept(server_socket, (struct sockaddr *)&client_addr, &client_len);
        if (client_socket < 0) { perror("Erro em accept"); 
            continue; }
        
        printf("Nova Conexão. Criando thread...\n");
        
        // Cria uma thread para lidar com o cliente
        pthread_t thread_id;
        
        // Aloca memória para passar o socket para a thread
        int *new_sock = (int *)malloc(sizeof(int));
        if (new_sock == NULL) {
            perror("Erro ao alocar memória para o socket");
            close(client_socket);
            continue;
        }
        *new_sock = client_socket;
        
        // Cria a thread, passando a função handle_client e o novo socket
        if (pthread_create(&thread_id, NULL, handle_client, (void *)new_sock) < 0) {
            perror("Erro ao criar a thread");
            free(new_sock);
            close(client_socket);
            continue;
        }        
        // Desanexa a thread para que seus recursos sejam liberados automaticamente ao terminar
        pthread_detach(thread_id);
    }

    close(server_socket);
    return 0;
}