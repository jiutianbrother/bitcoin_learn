#include "adapter/net_adapter.h"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <sys/types.h>
#include <ifaddrs.h>

void GetAllLocalAddress(std::vector<ip::address> &result)
{
    struct ifaddrs *ifaddr;
    int family;
    
    int ret = getifaddrs(&ifaddr);
    if (ret < 0)
        return;

    /* Walk through linked list, maintaining head pointer so we
        can free list later */
    for (struct ifaddrs *ifa = ifaddr; ifa != NULL;
            ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == NULL)
            continue;

        family = ifa->ifa_addr->sa_family;
        if (family == AF_INET) {
            auto *addr = (struct sockaddr_in *)(ifa->ifa_addr);
            result.push_back(ip::address(ip::address_v4(ntohl(addr->sin_addr.s_addr))));
        } else if (family == AF_INET6) {
            auto *addr = (struct sockaddr_in6 *)(ifa->ifa_addr);
            std::array<unsigned char, 16> v6_addr;
            std::copy(std::begin(addr->sin6_addr.s6_addr), 
                std::end(addr->sin6_addr.s6_addr), v6_addr.begin());
            result.push_back(ip::address(ip::address_v6(v6_addr, addr->sin6_scope_id)));
        }
    }
    freeifaddrs(ifaddr);
}
