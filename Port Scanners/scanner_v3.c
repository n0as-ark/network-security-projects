#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/time.h>
#include <sys/select.h>

const int TIMEOUT_SECONDS = 1;
#define BATCH_SIZE 200

struct conn{
    int fd;
    int port;
    const char *state;      // NULL until decided
};

// start a non-blocking connect to one port; state is NULL if still pending,
// fd is -1 if the socket couldn't be created.
struct conn start_connect(const struct sockaddr_in *target, int port){
    struct conn c;
    c.port = port;
    c.state = NULL;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if(sock < 0){
        perror("socket");
        c.fd = -1;
        return c;
    }
    c.fd = sock;

    // switch the socket into non-blocking mode
    int flags = fcntl(sock, F_GETFL);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    // local copy of the address so we can set this port
    struct sockaddr_in t = *target;
    t.sin_port = htons(port);

    int conn_status = connect(sock, (struct sockaddr *)&t, sizeof(t));
    if(conn_status == 0){
        c.state = "OPEN";
    }else if(conn_status == -1){
        if(errno == EINPROGRESS){
            // still pending; state stays NULL
        }else if(errno == ECONNREFUSED){
            c.state = "CLOSED";
        }else{
            c.state = "ERROR";
        }
    }
    return c;
}

// read a ready socket's outcome: "OPEN" or "CLOSED".
const char *socket_outcome(int fd){
    int result;
    socklen_t len = sizeof(result);
    getsockopt(fd, SOL_SOCKET, SO_ERROR, &result, &len);
    return (result == 0) ? "OPEN" : "CLOSED";
}

// wait on a whole batch, then mark unresolved sockets FILTERED.
void wait_batch(struct conn *batch, int count, int pending_count){
    struct timeval start;
    gettimeofday(&start, NULL);

    while(pending_count > 0){
        // calculate the remaining time
        struct timeval now;
        gettimeofday(&now, NULL);
        long elapsed_us = (now.tv_sec - start.tv_sec) * 1000000L
                        + (now.tv_usec - start.tv_usec);
        long remaining_us = TIMEOUT_SECONDS * 1000000L - elapsed_us;
        if(remaining_us <= 0) break;

        struct timeval timeout;
        timeout.tv_sec = remaining_us / 1000000;
        timeout.tv_usec = remaining_us % 1000000;

        // build a set from every pending socket
        fd_set sock_set;
        FD_ZERO(&sock_set);
        int max_fd = 0;
        for(int i = 0; i < count; i++){
            if(batch[i].state == NULL){
                FD_SET(batch[i].fd, &sock_set);
                if(batch[i].fd > max_fd) max_fd = batch[i].fd;
            }
        }

        int ready = select(max_fd + 1, NULL, &sock_set, NULL, &timeout);
        if(ready == 0) break;

        if(ready > 0){
            for(int i = 0; i < count; i++){
                if(batch[i].state == NULL && FD_ISSET(batch[i].fd, &sock_set)){
                    batch[i].state = socket_outcome(batch[i].fd);
                    pending_count--;
                }
            }
        }
    }

    // leftovers (silent pending) are filtered
    for(int i = 0; i < count; i++)
        if(batch[i].state == NULL)
            batch[i].state = "FILTERED";
}

// print each port's state and close every socket.
void report_and_close(struct conn *batch, int count){
    for(int i = 0; i < count; i++){
        printf("Port %d is %s\n", batch[i].port, batch[i].state);
        close(batch[i].fd);
    }
}

int main(int argc, char *argv[]){
    if(argc != 4){  //3 arguments + program name are expected
        fprintf(stderr,"Usage: %s <ip> <start_port> <end_port>\n", argv[0]);
        return 1;
    }

    const char *ip = argv[1];
    int start_port = atoi(argv[2]);
    int end_port = atoi(argv[3]);

    // build target address
    struct sockaddr_in target;
    memset(&target, 0, sizeof(target)); // zero out the address struct before filling it
    target.sin_family = AF_INET;
    if(inet_pton(AF_INET, ip, &target.sin_addr) != 1){  //check the return ad bail out on a bad address
        fprintf(stderr, "Invalid IP address: %s\n", ip);
        return 1;
    }

    for(int base = start_port; base <= end_port; base += BATCH_SIZE){
        struct conn batch[BATCH_SIZE];  // this batch's connections
        int count = 0;                  // how many sockets actually created
        int pending_count = 0;          // number of pending connects

        
        // start a non-blocking connect for each port in this batch
        for(int port = base; port < base + BATCH_SIZE && port <= end_port; port++){
            struct conn c = start_connect(&target, port);
            if(c.fd < 0) continue;  //skip this port and move to the next one
            if(c.state == NULL) pending_count++;    // count the pending connects
            batch[count++] = c;
        }

        // store all pending connects in a set and let them run until the set timeout
        wait_batch(batch, count, pending_count);

        // report and close every socket
        report_and_close(batch, count);
    }
    return 0;
}