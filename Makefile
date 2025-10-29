# Variaveis
CC = gcc
# Flags de compilacao padrao
CFLAGS = -Wall -Wextra
# Flag para o servidor que utiliza pthreads
LDFLAGS_SERVER = -pthread

# Nomes dos arquivos
SOURCE_CLIENTE = client.c
TARGET_CLIENTE = client
SOURCE_SERVIDOR = server.c
TARGET_SERVIDOR = servidor

# Regra padrao: compila todos
all: $(TARGET_CLIENTE) $(TARGET_SERVIDOR)

# Regra para compilar o cliente HTTP
$(TARGET_CLIENTE): $(SOURCE_CLIENTE)
	$(CC) $(CFLAGS) $< -o $@

# Regra para compilar o servidor HTTP (inclui -pthread)
$(TARGET_SERVIDOR): $(SOURCE_SERVIDOR)
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS_SERVER)

# Regra para limpeza (remove os executaveis)
clean:
	rm -f $(TARGET_CLIENTE) $(TARGET_SERVIDOR)

# Regra para garantir que os alvos sao nomes de arquivos e nao regras
.PHONY: all clean