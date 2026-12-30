# Network Security Projects

A set of small network security tools I'm building in C to understand how they work at a lower level.

## Port Scanners

A TCP port scanner built up over three versions, each one addressing a limitation of the one before it.

- `scanner_v1.c` is a basic scanner using a blocking `connect()`. It checks one port at a time and only tells open from not open.
- `scanner_v2.c` uses a non-blocking `connect()` with a one-second timeout, so it can tell open, closed, and filtered ports apart without hanging on filtered ones.
- `scanner_v3.c` scans ports concurrently in batches, waiting on a whole batch at once with `select()` instead of one port at a time.

### Building and running

The scanners are in the `Port Scanners` folder. From there:

```
gcc -o scanner scanner_v3.c
./scanner <ip> <start_port> <end_port>
```

For example:

```
./scanner 127.0.0.1 1 1024
```

It uses `connect()`, so it runs without root.

## Packet Sniffers

A packet sniffer built with libpcap that captures traffic off a network interface and prints a summary of each packet.

- `sniffer_v1.c` captures IPv4 packets on a given interface and prints the source IP, destination IP, and protocol (TCP, UDP, or ICMP).
- `sniffer_v2.c` parses the TCP and UDP headers to add source and destination ports, so each line shows `src:port -> dst:port`.
- `sniffer_v3.c` adds an optional BPF filter, so it can capture only the traffic you ask for, such as a single port, host, or protocol.

### Building and running

The sniffers are in the `Packet Sniffers` folder. From there:

```
gcc sniffer_v3.c -o sniffer -lpcap
sudo ./sniffer <interface> [filter]
```

For example:

```
sudo ./sniffer en0 "tcp port 80"
```

The filter is optional, and with no filter it captures everything. It captures raw packets, so it needs root (hence `sudo`) and the `-lpcap` flag to link the libpcap library.

## Disclaimer

These tools are for learning and for use on systems I own or have permission to test. Scanning hosts or networks you do not have permission to scan may break the law or a provider's terms of service. Use them at your own risk. I am not responsible for any misuse or for any damage that comes from using this code.

## License

Released under the MIT License. See the LICENSE file for details.
