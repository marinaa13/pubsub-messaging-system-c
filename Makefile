CFLAGS = -Wall -g -Werror -Wno-error=unused-variable

# Portul pe care asculta serverul
PORT = 12345

# Adresa IP a serverului
IP_SERVER = 127.0.0.1

ID_CLIENT = 4018

all: server subscriber

common.o: common.cpp

# Compileaza server.cpp
server: server.cpp common.o

# Compileaza subscriber.cpp
subscriber: subscriber.cpp common.o

.PHONY: clean run_server run_subscriber

# Ruleaza serverul
run_server:
	./server ${PORT}

# Ruleaza clientul TCP	
run_subscriber:
	./subscriber <ID_CLIENT> <IP_SERVER> <PORT>

clean:
	rm -rf server subscriber *.o *.dSYM
