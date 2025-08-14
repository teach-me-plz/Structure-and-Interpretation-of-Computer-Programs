#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

fd_set all_set;
fd_set read_set;
fd_set write_set;
int max_fd = 0;
int count = 0;

typedef struct {
  int id;
  char *msg;
} client;

char send_buffer[1001];
char recv_buffer[1001];

client clients[100];

int extract_message(char **buf, char **msg) {
  char *newbuf;
  int i;

  *msg = 0;
  if (*buf == 0)
    return (0);
  i = 0;
  while ((*buf)[i]) {
    if ((*buf)[i] == '\n') {
      newbuf = calloc(1, sizeof(*newbuf) * (strlen(*buf + i + 1) + 1));
      if (newbuf == 0)
        return (-1);
      strcpy(newbuf, *buf + i + 1);
      *msg = *buf;
      (*msg)[i + 1] = 0;
      *buf = newbuf;
      return (1);
    }
    i++;
  }
  return (0);
}

char *str_join(char *buf, char *add) {
  char *newbuf;
  int len;

  if (buf == 0)
    len = 0;
  else
    len = strlen(buf);
  newbuf = malloc(sizeof(*newbuf) * (len + strlen(add) + 1));
  if (newbuf == 0)
    return (0);
  newbuf[0] = 0;
  if (buf != 0)
    strcat(newbuf, buf);
  free(buf);
  strcat(newbuf, add);
  return (newbuf);
}

void arg_error() {
  write(2, "Wrong number of arguments\n", 26);
  exit(1);
}

void fatal_error() {
  write(2, "Fatal error\n", 12);
  exit(1);
}

void notify(int author, char *str) {
  for (int fd = 0; fd <= max_fd; fd++) {
    if (FD_ISSET(fd, &write_set) && fd != author) {
      send(fd, str, strlen(str), 0);
    }
  }
}

void send_msg(int fd) {
  char *msg;

  while (extract_message(&(clients[fd].msg), &msg)) {
    sprintf(send_buffer, "client %d: ", clients[fd].id);
    notify(fd, send_buffer);
    notify(fd, msg);
    free(msg);
  }
}

void register_new_client(int fd) {
  if (max_fd < fd) {
    max_fd = fd;
  }

  clients[fd].id = count;
  count++;
  clients[fd].msg = 0;
  FD_SET(fd, &all_set);
  sprintf(send_buffer, "server: client %d just arrived\n", clients[fd].id);
  notify(fd, send_buffer);
}

void remove_client(int fd) {
  sprintf(send_buffer, "server: client %d just left\n", clients[fd].id);
  notify(fd, send_buffer);
  free(clients[fd].msg);
  FD_CLR(fd, &all_set);
  close(fd);
}

int main(int ac, char **av) {
  if (ac != 2)
    arg_error();

  FD_ZERO(&all_set);

  int sockfd;
  sockfd = socket(AF_INET, SOCK_STREAM, 0);
  if (sockfd == -1)
    fatal_error();

  max_fd = sockfd;
  FD_SET(max_fd, &all_set);

  struct sockaddr_in servaddr;
  bzero(&servaddr, sizeof(servaddr));

  // assign IP, PORT
  servaddr.sin_family = AF_INET;
  servaddr.sin_addr.s_addr = htonl(2130706433); // 127.0.0.1
  servaddr.sin_port = htons(atoi(av[1]));

  if ((bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr))) != 0)
    fatal_error();
  if (listen(sockfd, 10) != 0)
    fatal_error();

  while (1) {
    read_set = write_set = all_set;

    if (select(max_fd + 1, &read_set, &write_set, NULL, NULL) < 0)
      fatal_error();

    for (int fd = 0; fd <= max_fd; fd++) {
      if (!FD_ISSET(fd, &read_set)) {
        continue;
      }
      if (fd == sockfd) {
        socklen_t len = sizeof(servaddr);
        int connfd = accept(sockfd, (struct sockaddr *)&servaddr, &len);
        if (connfd >= 0) {
          register_new_client(connfd);
          break;
        }
      } else {
        int ret = recv(fd, recv_buffer, 1000, 0);
        if (ret <= 0) {
          remove_client(fd);
          break;
        }
        recv_buffer[ret] = 0;
        clients[fd].msg = str_join(clients[fd].msg, recv_buffer);
        send_msg(fd);
      }
    }
  }
}
