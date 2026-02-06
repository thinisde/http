#include "server.h"
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

struct Server server_constr(int domain, int port, int service, int protocol,
                            int backlog, u_long interface,
                            void (*launch)(struct Server *server)) {
  struct Server server;

  server.domain = domain;
  server.service = service;
  server.port = port;
  server.protocol = protocol;
  server.backlog = backlog;

  server.address.sin_family = domain;
  server.address.sin_port = htons(port);
  server.address.sin_addr.s_addr = htonl(interface);

  server.socket = socket(domain, service, protocol);
  if (server.socket < 0) {
    perror("Failed to initialize/connect to server...\n");
    exit(EXIT_FAILURE);
  }

  signal(SIGPIPE, SIG_IGN);

  if (bind(server.socket, (struct sockaddr *)&server.address,
           sizeof(server.address)) < 0) {
    perror("Failed to bind socket...\n");
    exit(EXIT_FAILURE);
  }

  if (listen(server.socket, server.backlog) < 0) {
    perror("Failed to start listening...\n");
    exit(EXIT_FAILURE);
  }

  server.launch = launch;
  return server;
}

static void print_sanitized(const char *buf, size_t len) {
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)buf[i];
    if (c == '\n' || c == '\r' || c == '\t') {
      putchar(c);
    } else if (isprint(c)) {
      putchar(c);
    } else {
      printf("\\x%02X", c);
    }
  }
  putchar('\n');
}

void launch(struct Server *server) {
  char buffer[BUFFER_SIZE];
  while (1) {
    printf("--- Waiting for connection ---\n");
    int addrlen = sizeof(server->address);
    int new_socket = accept(server->socket, (struct sockaddr *)&server->address,
                            (socklen_t *)&addrlen);
    if (new_socket < 0) {
      perror("Failed to accept connection...\n");
      continue;
    }
    struct timeval tv;
    tv.tv_sec = 5;
    tv.tv_usec = 0;
    if (setsockopt(new_socket, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
      perror("Failed to set receive timeout...\n");
      close(new_socket);
      continue;
    }
    ssize_t bytesRead = read(new_socket, buffer, BUFFER_SIZE - 1);
    if (bytesRead >= 0) {
      buffer[bytesRead] = '\0';
      print_sanitized(buffer, (size_t)bytesRead);
    } else {
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        perror("Read timed out...\n");
      } else {
        perror("Error reading buffer...\n");
      }
      close(new_socket);
      continue;
    }
    char *response = "HTTP/1.1 200 OK\r\n"
                     "Content-Type: text/html; charset=UTF-8\r\n\r\n"
                     "<!DOCTYPE html>\r\n"
                     "<html>\r\n"
                     "<head>\r\n"
                     "<title>Testing Basic HTTP-SERVER</title>\r\n"
                     "</head>\r\n"
                     "<body>\r\n"
                     "Hello, World!\r\n"
                     "</body>\r\n"
                     "</html>\r\n";
    if (write(new_socket, response, strlen(response)) < 0) {
      perror("Error writing response...\n");
    }
    close(new_socket);
  }
}
