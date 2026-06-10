#pragma once

/* boost::asio */
namespace asio = boost::asio;
namespace ip = asio::ip;
using boost_ec = boost::system::error_code;
using address = ip::address;
using address_v4 = ip::address_v4;
using address_v6 = ip::address_v6;
using tcp = ip::tcp;
