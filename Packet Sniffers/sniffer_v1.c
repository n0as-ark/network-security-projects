#include <pcap.h>
#include <net/ethernet.h>
#include <netinet/ip.h>
#include <stdio.h>
#include <arpa/inet.h>

#define MAX_PACKET 65535    // 2^16 - 1; the largest number a 16-bit field can hold
#define TIMEOUT_MS 1000

void got_packet(u_char *user, const struct pcap_pkthdr *header, const u_char *packet){
    // frame begins with the Ethernet header
    struct ether_header *eth = (struct ether_header *)packet;

    // only handle IPv4; skip everything else
    if(ntohs(eth->ether_type) != ETHERTYPE_IP)
        return;

    // IP header sits right after the 14-byte Ethernet header
    struct ip *ip_hdr = (struct ip *)(packet + 14);

    // identify the protocol
    const char *protocol;
    switch(ip_hdr->ip_p){
        case IPPROTO_TCP:   protocol = "TCP"; break;
        case IPPROTO_UDP:   protocol = "UDP"; break;
        case IPPROTO_ICMP:  protocol = "ICMP"; break;
        default:            protocol = "other"; break;
    }

    // print source first, then destination
    // each inet_ntoa result is used before the next call overwrites its shared buffer
    printf("%s -> ", inet_ntoa(ip_hdr->ip_src));
    printf("%s  [%s]\n", inet_ntoa(ip_hdr->ip_dst), protocol);
}
int main(int argc, char *argv[]){
    if(argc != 2){  // if the number of passed arguments isn't two
        fprintf(stderr, "Usage: %s <interface>\n", argv[0]);
        return 1;
    }
    const char *device = argv[1];   // interface name

    char errbuf[PCAP_ERRBUF_SIZE];  // hold error message if pcap_open_live fails

    // open a live capture session that captures whole packets
    pcap_t *handle = pcap_open_live(device, MAX_PACKET, 1, TIMEOUT_MS, errbuf);
    if(handle == NULL){
        fprintf(stderr, "Could not open %s: %s\n", device, errbuf);
        return 1;
    }

    // confirm whether the device is an Ethernet interface
    if(pcap_datalink(handle) != DLT_EN10MB){
        fprintf(stderr, "Only Ethernet interfaces are supported (%s is not one).\n", device);
        pcap_close(handle); // close the session before returning
        return 1;
    }

    // start the capture loop
    pcap_loop(handle, 0, got_packet, NULL);     // 0 means capture forever

    // close the capture session and free the handle
    pcap_close(handle);
    
    return 0;
}