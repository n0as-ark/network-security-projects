#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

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

        // build target address
        struct sockaddr_in target;
        memset(&target, 0, sizeof(target)); // zero out the address struct before filling it
        target.sin_family = AF_INET;
        target.sin_port = htons(port);
        inet_pton(AF_INET, ip, &target.sin_addr);

        // connecting;
        if(connect(sock, (struct sockaddr *)&target, sizeof(target)) == 0){ 
            printf("Port %d is OPEN\n", port);
       
        }
        
        // close the socket
        close(sock);
    }
    return 0;
}