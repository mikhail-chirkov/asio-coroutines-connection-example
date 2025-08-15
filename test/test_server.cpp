#include <Connection.hpp>
#include <asio.hpp>
#include <future>
#include <print>

asio::awaitable<void> listen(asio::ip::port_type port) {
  // get the current context
  auto context = co_await asio::this_coro::executor;

  // create the acceptor
  auto acceptor = asio::ip::tcp::acceptor(context, {asio::ip::tcp::v4(), port});

  // vector of connections
  std::vector<std::unique_ptr<connection::Connection>> connections;

  for (;;) {
    // accept new connection
    auto socket = co_await acceptor.async_accept(asio::use_awaitable);

    // create the new connection object
    auto& connection = connections.emplace_back(
        std::make_unique<connection::Connection>(std::move(socket)));

    // start the connection loop
    connection->start();
  }
}

int main(int argc, char const* argv[]) {
  using namespace std::literals;

  // server parameters
  const auto port = asio::ip::port_type{8888};

  try {
    // asio context
    auto context = asio::io_context{};

    // accept new connections
    asio::co_spawn(context, listen(port), asio::detached);

    // run the context loop
    context.run();
  } catch (const std::exception& exception) {
    std::print("Server error :{}\n", exception.what());
  }

  return 0;
}
