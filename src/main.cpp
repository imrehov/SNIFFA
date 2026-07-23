#include <sys/socket.h>
#include <unistd.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <netinet/in.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>


int main(int argc, char* argv[]){

    if (argc!=2){
        std::cerr << "Usage: " << argv[0] << " <interface>\n";
        return 1;
    }

    /*
    decode string interface name (e.g.: enp3) to numerical values because kernel handles it in numbers
    */
    const std::string interface_name {argv[1]};

    const unsigned int interface_index {if_nametoindex(interface_name.c_str())};

    if (interface_index == 0){
        std::cerr << "if_nametoindex failed: " << std::strerror(errno) << '\n';
    }

    /*
    AF_PACKET: linux packet sockets
    SOCK_RAW: it includes link-layer header (unlike SOCK_DMESG)
    ETH_P_ALL: to receive all ethernet protocols (magic number in header, similar to interface num conversion)
    htons: store the protocol value in network byte order
    */
    const int socket_fd {socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL))};

    if (socket_fd == -1){
        std::cerr << "socket failed: " << std::strerror(errno) << '\n';

        return 1;
    }

    /*
    link-layer socket structure for linux
    bind = limits socket to selected interface
    */
    sockaddr_ll bind_address{};
    bind_address.sll_family = AF_PACKET;
    bind_address.sll_protocol = htons(ETH_P_ALL);
    bind_address.sll_ifindex = static_cast<int>(interface_index);

    if (bind(
            socket_fd,
            reinterpret_cast<sockaddr*>(&bind_address),
            sizeof(bind_address)
    ) == -1){
        std::cerr << "bind failed: " << std::strerror(errno) << '\n';

        close(socket_fd);

        return 1;
    }

    std::cout << "Listening on " << interface_name << " (index " << interface_index << ")\n";

    /*
    std::byte because the incoming data is unstructured binary data
    */
    std::array<std::byte, 65536> buffer{};

    while (true){
        sockaddr_ll source_address{};
        socklen_t source_address_len = sizeof(source_address);

        /*
        blocks until packet arrives, copies packet into buffer, returns number of bytes copied, fills source_address with metadata
        */
        const ssize_t received_bytes =
            recvfrom(socket_fd,
                    buffer.data(),
                    buffer.size(),
                    0,
                    reinterpret_cast<sockaddr*>(&source_address),
                    &source_address_len);

        if (received_bytes == -1){
            if (errno == EINTR){
                continue;
            }
            std::cerr << "recvfrom failed: " << std::strerror(errno) << '\n';
            break;
        }

        std::cout
            << "bytes=" << received_bytes
            << " protocol=0x"
            << std::hex
            << std::setw(4)
            << std::setfill('0')
            << ntohs(source_address.sll_protocol)
            << std::dec
            << " packet_type="
            << static_cast<unsigned int>(source_address.sll_pkttype)
            << '\n';
    }
    
    close(socket_fd);

    return 0;

}