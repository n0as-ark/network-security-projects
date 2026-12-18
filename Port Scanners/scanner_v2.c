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

int main(int argc, char *argv[]){
    if(argc != 4){  //3 arguments + program name are expected
        fprintf(stderr,"Usage: %s <ip> <start_port> <end_port>\n", argv[0]);
        return 1;
    }

    const char *ip = argv[1];
    int start_port = atoi(argv[2]);
    int end_port = atoi(argv[3]);

    for(int port = start_port; port <= end_port; port++){
        int sock = socket(AF_INET, SOCK_STREAM, 0);        // open a socket(IPv4, TCP, default protocol)
        
        // if socket creation fails
        if(sock < 0){
            perror("socket");   // print error message
            continue;           //skip this port and move to the next one
        }

        // switch the socket into non-blocking mode
        int flags = fcntl(sock, F_GETFL);           // read the socket's current flags
        fcntl(sock, F_SETFL, flags | O_NONBLOCK);   // write the flags back with the non-blocking flag added
        
        // build target address
        struct sockaddr_in target;
        memset(&target, 0, sizeof(target)); // zero out the address struct before filling it
        target.sin_family = AF_INET;
        target.sin_port = htons(port);
        if(inet_pton(AF_INET, ip, &target.sin_addr) != 1){  //check the return ad bail out on a bad address
            fprintf(stderr, "Invalid IP address: %s\n", ip);
            return 1;
        }

        // connecting
        int conn_status = connect(sock, (struct sockaddr *)&target, sizeof(target));
        const char *port_state = NULL;

        if(conn_status == 0){ 
            port_state = "OPEN";
        }else if(conn_status == -1){
            if(errno == EINPROGRESS){
                fd_set sock_set;            // declare the set
                FD_ZERO(&sock_set);         // clear it
                FD_SET(sock, &sock_set);    // add the socket

                // set a one-second timeout
                struct timeval timeout;
                timeout.tv_sec = TIMEOUT_SECONDS;
                timeout.tv_usec = 0;

                // wait for the socket to become writable
                int write_status = select(sock + 1, NULL, &sock_set, NULL, &timeout);
                if(write_status == 0){  // timeout expired with no answer
                    port_state = "FILTERED";
                }else if(write_status > 0){ // connection attempt to the port finished
                    // retireve the connect outcome off the socket
                    int result;
                    socklen_t len = sizeof(result);
                    getsockopt(sock, SOL_SOCKET, SO_ERROR, &result, &len);

                    if(result == 0){
                        port_state = "OPEN";
                    }else{
                        port_state = "CLOSED";
                    }
                }
            }else if(errno == ECONNREFUSED){
                port_state = "CLOSED";
            }else{
                printf("Port %d error: %s\n", port, strerror(errno));
            }
        }
        
        // print state
        if(port_state != NULL){
            printf("Port %d is %s\n", port, port_state);
        }
        

        // close the socket
        close(sock);
    }
    return 0;
}