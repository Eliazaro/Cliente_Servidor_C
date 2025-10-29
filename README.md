PROJETO: IMPLEMENTAÇÃO DE UM CLIENTE/SERVIDOR HTTP MULTITHREADED EM C

1. Apresentação

Este documento descreve a implementação de um sistema básico de comunicação Cliente/Servidor utilizando o protocolo HTTP/1.0. O projeto é composto por um servidor HTTP (server.c) capaz de atender várias requisições simultâneas utilizando threads e um cliente HTTP (client.c) que realiza requisições GET e salva o conteúdo retornado.

2. Resumo do arquivos:
server.c
    Implementa o servidor HTTP. O servidor opera na porta 5050 e utiliza threads POSIX (Pthreads) para gerenciar cada conexão de cliente de forma concorrente.
    Funcionalidades:
    - Atendimento a requisições HTTP GET.
    - Serviço de arquivos estáticos a partir de um diretório base (`WEB_ROOT`).
    - Geração de listagem HTML para diretórios sem `index.html`.
    - Respostas HTTP formatadas (Status 200 OK, 400 Bad Request, 403 Forbidden, 404 Not Found, 500 Internal Error).

client.c
    Implementa um cliente HTTP simples, capaz de realizar o download de recursos especificados por uma URL.
    Funcionalidades:
    - Parsing básico de URL (extração de host, porta e caminho).
    - Conexão TCP via Sockets.
    - Envio da requisição HTTP/1.0.
    - Verificação estrita do status de resposta ('200 OK').
    - Cria o diretório 'client_saves' para salvar o corpo da resposta em um arquivo.

Makefile
    Automatiza o processo de compilação. Inclui as flags `-pthread` para a correta vinculação da biblioteca de threads do servidor.

3. Requisitos para compilação e ambiente

O projeto requer um ambiente de desenvolvimento C com suporte ao compilador GCC e às bibliotecas de Sockets (BSD/POSIX) e Pthreads.

4. Instruções de Compilação

A compilação dos módulos Cliente e Servidor é gerenciada pelo Makefile.

Comando:
make
Gera os executáveis `client` e `servidor`.

5. Instruções de Execução

Inicialização do Servidor
O servidor exige o caminho do diretório raiz que será servido como argumento.
Sintaxe:
./servidor <diretorio_base>
Exemplo:
./servidor ./dados_web
O servidor será inicializado e escutará por conexões na porta 5050 e exibirá a seguinte mensagem: 'Servidor HTTP rodando na porta 5050. Servindo: ./dados_web.

Execução do Cliente
O cliente aceita a URL completa do recurso como argumento, incluindo o protocolo HTTP.
Sintaxe:
./client <URL_completa>
Exemplo (Requisitando o servidor local):
./client http://localhost:5050/documento.pdf ou ./client http://localhost:5050

Obs.: Os arquivos baixados pelo cliente serão salvos no subdiretório `client_saves/` criado automaticamente no diretório de execução do cliente.

6. LIMPEZA

Para remover os executáveis gerados, utilize o comando:

make clean