#include <atomic>
#include <boost/asio.hpp>
#include <boost/cobalt/main.hpp>
#include <boost/cobalt/promise.hpp>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

namespace cobalt = boost::cobalt;
namespace asio = boost::asio;
using tcp = asio::ip::tcp;

std::atomic<bool> running{true};

cobalt::promise<void> receive_messages(tcp::socket& socket) {
  asio::streambuf buffer;

  try {
    while (running) {
      co_await asio::async_read_until(socket, buffer, '\n', cobalt::use_op);

      std::string message;
      std::istream input(&buffer);

      std::getline(input, message);

      std::cout << "\r" << message << "\n> " << std::flush;
    }
  } catch (const std::exception&) {
    running = false;
    std::cout << "\nDisconnected from server.\n";
  }
}

cobalt::main co_main(int argc, char* argv[]) {
  auto executor = co_await cobalt::this_coro::executor;

  std::string host = "127.0.0.1";
  std::string port = "55555";

  if (argc > 1) host = argv[1];

  if (argc > 2) port = argv[2];

  tcp::resolver resolver(executor);
  tcp::socket socket(executor);

  try {
    auto endpoints =
        co_await resolver.async_resolve(host, port, cobalt::use_op);

    co_await asio::async_connect(socket, endpoints, cobalt::use_op);

    std::cout << "Connected to chat server.\n";

    std::string name;

    std::cout << "Enter your name: ";
    std::getline(std::cin, name);

    if (name.empty()) name = "Anonymous";

    name += '\n';

    co_await asio::async_write(socket, asio::buffer(name), cobalt::use_op);

    // Run receiver concurrently.
    auto receiver = receive_messages(socket);

    std::string message;

    while (running && std::getline(std::cin, message)) {
      if (message == "/quit") break;

      message += '\n';

      co_await asio::async_write(socket, asio::buffer(message), cobalt::use_op);
    }

    running = false;

    socket.close();

    try {
      co_await receiver;
    } catch (...) {
    }
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << '\n';
  }

  co_return 0;
}