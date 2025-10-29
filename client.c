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
#include <netdb.h>
#include <errno.h>
#include <sys/stat.h> // Incluído para usar mkdir

#define BUFFER_SIZE 4096
#define PORTA_PADRAO 80
#define DIR_SAVES "client_saves" // Diretório para salvar

char *extraiNomeArquivo(const char *caminho) {
    char *last_slash = strrchr(caminho, '/');
    
    // Se não houver barra ou o caminho terminar em /
    if (last_slash == NULL || *(last_slash + 1) == '\0') {
        return "index.html"; 
    }    
    char *nome_base = last_slash + 1;
    
    // Não permite . ou .. como nome de arquivo
    if (strcmp(nome_base, ".") == 0 || strcmp(nome_base, "..") == 0) {
        return "index.html";
    }
    
    return nome_base;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s http://<host>[:<portaa>]/<caminho>\n", argv[0]);
        return 1;
    }

    // Variáveis
    int client_socket;
    struct sockaddr_in server_addr;
    struct hostent *server;
    
    char *url = argv[1];
    char host[256], caminho[2048];
    int porta = PORTA_PADRAO;
    
    // Parsing da URL
    // Remove "http://"
    char *url_inicio = strstr(url, "http://");
    if (!url_inicio) {
        fprintf(stderr, "ERRO: URL deve começar com 'http://'\n");
        return 1;
    }
    url_inicio += 7;

    // Encontra o caminho
    char *caminho_inicio = strchr(url_inicio, '/');
    if (caminho_inicio) {
        // Copia o caminho (incluindo a barra inicial)
        strncpy(caminho, caminho_inicio, sizeof(caminho) - 1);
        caminho[sizeof(caminho) - 1] = '\0';

        // Copia o host (parte entre "http://" e a primeira "/")
        int host_len = caminho_inicio - url_inicio;
        strncpy(host, url_inicio, host_len);
        host[host_len] = '\0';
    } else {
        // URL sem caminho, usa "/" como padrão
        strcpy(host, url_inicio);
        strcpy(caminho, "/");
    }

    // Checa por porta na string do host (mínimo, sem erro)
    char *porta_inicio = strchr(host, ':');
    if (porta_inicio) {
        *porta_inicio = '\0'; // Termina o host no ':'
        porta = atoi(porta_inicio + 1); // Pega a porta
    }
    
    char *nome_arquivo_base = extraiNomeArquivo(caminho);
    char nome_arquivo_completo[2048 + 30]; // Buffer para o caminho completo

    // Cria o diretório de salvamento se ele não existir
    if (mkdir(DIR_SAVES, 0777) == -1) {
        if (errno != EEXIST) {
            perror("Erro ao criar o diretorio de para salvar os arquivos");
            return 8; 
        }
    }

    // Constrói o caminho completo: "client_saves/nome_do_arquivo"
    snprintf(nome_arquivo_completo, sizeof(nome_arquivo_completo), "%s/%s", DIR_SAVES, nome_arquivo_base);

    printf("Host: %s, portaa: %d, Caminho: %s, Salvando como: %s\n", host, porta, caminho, nome_arquivo_completo);

    // Cria o socket e conecta ao servidor
    client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0) {
        perror("Erro ao criar o socket");
        return 2;
    }
    server = gethostbyname(host);
    if (server == NULL) {
        fprintf(stderr, "ERRO: Host desconhecido.\n");
        close(client_socket);
        return 3;
    }
    // Configura o endereço do servidor
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(porta);
    memcpy(&server_addr.sin_addr.s_addr, server->h_addr_list[0], server->h_length);

    if (connect(client_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Erro ao conectar");
        close(client_socket);
        return 4;
    }
    char request[BUFFER_SIZE];
    // Prepara a requisição HTTP GET (1.0 porque é mais simples)
    snprintf(request, BUFFER_SIZE, "GET %s HTTP/1.0\r\nHost: %s\r\n\r\n", caminho, host);
    
    printf("Enviando requisição:\n%s", request);

    if (send(client_socket, request, strlen(request), 0) < 0) {
        perror("Erro ao enviar requisição");
        close(client_socket);
        return 5;
    }

    // Variáveis para recebimento
    char buffer[BUFFER_SIZE];
    int bytes_recebidos;
    int fim_header = 0;
    
    // Abre o arquivo de destino para escrita binária
    FILE *file = fopen(nome_arquivo_completo, "wb");
    if (!file) {
        perror("Erro ao abrir arquivo de destino");
        close(client_socket);
        return 6;
    }

    // Loop de recebimento
    while ((bytes_recebidos = recv(client_socket, buffer, BUFFER_SIZE - 1, 0)) > 0) {
        if (!fim_header) {
            buffer[bytes_recebidos] = '\0';
            // Procura o fim do cabeçalho HTTP
            char *header_delim = strstr(buffer, "\r\n\r\n");
            
            if (header_delim) {
                // Fim do cabeçalho encontrado
                fim_header = 1;
                
                // Verifica o status da resposta HTTP
                char status_resposta[256];
                strncpy(status_resposta, buffer, header_delim - buffer);
                status_resposta[header_delim - buffer] = '\0';
                
                // Verifica por " 200 " (com espaços) em vez de "200 OK"
                if (strstr(status_resposta, " 200 ") == NULL) {
                    fprintf(stderr, "ERRO HTTP:\n%s\n", status_resposta);
                    fclose(file);
                    remove(nome_arquivo_completo); // Remove o arquivo parcialmente salvo
                    close(client_socket);
                    return 7;
                }
                
                // Calcula onde o corpo do arquivo começa
                int body_offset = (header_delim - buffer) + 4; // +4 para "\r\n\r\n"
                int body_len = bytes_recebidos - body_offset;
                
                // Escreve o corpo do arquivo
                if (body_len > 0) {
                    fwrite(buffer + body_offset, 1, body_len, file);
                }
            }
        } else {
            // Escreve o restante no arquivo
            fwrite(buffer, 1, bytes_recebidos, file);
        }
    }

    if (bytes_recebidos < 0) {
        perror("Erro durante o recebimento de dados");
    }

    printf("Arquivo '%s' salvo com sucesso.\n", nome_arquivo_completo);

    // Fecha recursos
    fclose(file);
    close(client_socket);
    return 0;
}