#include <pcap.h>
#include <net/ethernet.h>
#include <netinet/ip.h>
#include <stdio.h>
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <stdbool.h>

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
    int ip_header_len = ip_hdr->ip_hl * 4;                      // ip_hl is measured in 32-bit words
    const u_char *transport = packet + 14 + ip_header_len;      // transport header start

    int src_port = 0, dst_port = 0;
    bool has_ports = false;

    // identify the protocol
    const char *protocol;
    switch(ip_hdr->ip_p){
        case IPPROTO_TCP:   {
            protocol = "TCP"; 
            struct tcphdr *tcp_hdr = (struct tcphdr *)transport;
            src_port = ntohs(tcp_hdr->th_sport);
            dst_port = ntohs(tcp_hdr->th_dport);
            has_ports = true; 
            break;
        }
        case IPPROTO_UDP:   {
            protocol = "UDP"; 
            struct udphdr *udp_hdr = (struct udphdr *)transport;
            src_port = ntohs(udp_hdr->uh_sport);
            dst_port = ntohs(udp_hdr->uh_dport);
            has_ports = true; 
            break;
        }
        case IPPROTO_ICMP:  protocol = "ICMP"; break;
        default:            protocol = "other"; break;
    }

    // print source first, then destination
    // each inet_ntoa result is used before the next call overwrites its shared buffer
    if(has_ports){
        // print "src_ip:src_port -> dst_ip:dst_port    [protocol]"
        printf("%s:%d -> ", inet_ntoa(ip_hdr->ip_src), src_port);
        printf("%s:%d   [%s]\n", inet_ntoa(ip_hdr->ip_dst), dst_port, protocol);

    }else{
        // print "src_ip -> dst_ip    [protocol]"
        printf("%s -> ", inet_ntoa(ip_hdr->ip_src));
        printf("%s  [%s]\n", inet_ntoa(ip_hdr->ip_dst), protocol);
    }
}
int main(int argc, char *argv[]){
    setvbuf(stdout, NULL, _IONBF, 0);   // flush output immediately, no buffer
    if(argc != 2 && argc != 3){  // need an interface, with an optional filter
        fprintf(stderr, "Usage: %s <interface> [filter]\n", argv[0]);
        return 1;
    }
    const char *device = argv[1];   // interface name
    const char *filter = (argc == 3) ? argv[2] : NULL;      // optional filter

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

    // apply a filter if it was provided
    if(filter != NULL){
        struct bpf_program fp;

        if(pcap_compile(handle, &fp, filter, 1, PCAP_NETMASK_UNKNOWN) == -1){
            fprintf(stderr, "Filter error: %s\n", pcap_geterr(handle));
            pcap_close(handle);
            return 1;
        }
        if(pcap_setfilter(handle, &fp) == -1){
            fprintf(stderr, "Filter error: %s\n", pcap_geterr(handle));
            pcap_close(handle);
            return 1;
        }

        pcap_freecode(&fp);     // free the memory allocated for the compiled filter
    }

    // start the capture loop
    pcap_loop(handle, 0, got_packet, NULL);     // 0 means capture forever

    // close the capture session and free the handle
    pcap_close(handle);
    
    return 0;
}