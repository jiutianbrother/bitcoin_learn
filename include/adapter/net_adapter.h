#pragma once

#include <boost/asio.hpp>
#include <vector>

#include "utils/boost_alias.h"

void GetAllLocalAddress(std::vector<ip::address> &result);
