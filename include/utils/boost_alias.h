#pragma once

#include <boost/asio.hpp>

/* boost::asio */
namespace asio = boost::asio;
namespace ip = asio::ip;
using boost_ec = boost::system::error_code;
using tcp = ip::tcp;
