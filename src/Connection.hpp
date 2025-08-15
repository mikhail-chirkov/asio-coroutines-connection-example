
#pragma once
#include <asio.hpp>
#include <asio/experimental/awaitable_operators.hpp>
#include <asio/experimental/concurrent_channel.hpp>
#include <coroutine>
#include <print>

#include "DummyReadParser.hpp"

namespace connection {

/// @brief The connection class reads/writes data to the socket and communicates
/// with hypothetical message/application layer entities. The read direction
/// feeds all received bytes to the dummy parser. The write direction uses the
/// thread-safe asio::concurrent_channel to provide write data for the
/// connection.
class Connection {
 public:
  Connection(asio::ip::tcp::socket&& socket)
      : _socket{std::move(socket)},
        _writeChannel{_socket.get_executor(), kWriteChannelSize} {}

  /// @brief Start the coroutines with cancellation slots attached
  auto start() -> void {
    // read
    asio::co_spawn(
        _socket.get_executor(), readCoroutine(kHeartbeatTimeout),
        asio::bind_cancellation_slot(_readSignal.slot(), asio::detached));

    // write
    asio::co_spawn(
        _socket.get_executor(), writeCoroutine(),
        asio::bind_cancellation_slot(_writeSignal.slot(), asio::detached));
  }

  /// @brief Stop both coroutines through thread-safe asio::post
  auto stop() -> void {
    // send terminal  stop to context?
    asio::post(_socket.get_executor(), [&]() {
      _readSignal.emit(asio::cancellation_type::terminal);
      _writeSignal.emit(asio::cancellation_type::terminal);
    });
  }

  /// @brief Get reference to the thread-safe write channel to write
  /// data asynchronously
  auto writeChannel() -> auto& { return _writeChannel; }

 private:
  /// @brief This coroutine reads data from the socket and feeds in to the
  /// Message-level parser
  template <typename Rep, typename Period>
  auto readCoroutine(std::chrono::duration<Rep, Period> heartbeatTimeout)
      -> asio::awaitable<void> {
    using namespace asio::experimental::awaitable_operators;

    // create the read buffer
    std::array<std::byte, kReadBufferSize> buffer;

    // create the heartbeat timer
    asio::steady_timer heartbeatTimer{co_await asio::this_coro::executor};
    heartbeatTimer.expires_after(heartbeatTimeout);

    // reset the cancellation state
    co_await asio::this_coro::reset_cancellation_state();

    for (;;) {
      // wait for data or the timeout
      auto resultVariant = co_await (
          _socket.async_read_some(asio::buffer(buffer),
                                  asio::as_tuple(asio::use_awaitable)) ||
          heartbeatTimer.async_wait(asio::as_tuple(asio::use_awaitable)));

      // check the global stop
      if ((co_await asio::this_coro::cancellation_state).cancelled() !=
          asio::cancellation_type::none) {
        stopInternal();
        co_return;
      }

      switch (resultVariant.index()) {
        // some data read
        case 0: {
          // get the read tuple
          auto [errorCode, readSize] = std::get<0>(resultVariant);

          // handle errors if there are any
          if (errorCode) {
            handleError(errorCode);
            co_return;
          }

          // TODO: handle 0 bytes read
          if (readSize == 0) {
            continue;
          }

          // reset the heartbeat timer after receiving any data
          heartbeatTimer.expires_after(heartbeatTimeout);

          // feed data to the parser
          _reader.feed(std::span{buffer.begin(), readSize});
          break;
        }
        // missed heartbeat
        case 1: {
          handleMissedHeartbeat();
          break;
        }
      }
    }
  }

  /// @brief This coroutine reads data from the channel, that is sent from
  /// the upstream Message-level. Then forwards it to the socket
  auto writeCoroutine() -> asio::awaitable<void> {
    // reset the cancellation state
    co_await asio::this_coro::reset_cancellation_state();

    for (;;) {
      // read the data from the channel to the temp buffer
      auto [errorCode, buffer] = co_await _writeChannel.async_receive(
          asio::as_tuple(asio::use_awaitable));

      // check the global stop
      if ((co_await asio::this_coro::cancellation_state).cancelled() !=
          asio::cancellation_type::none) {
        stopInternal();
        co_return;
      }

      // handle errors if there are any
      if (errorCode) {
        handleError(errorCode);
        co_return;
      }

      // count written bytes
      std::size_t bytesWritten{0};

      // write data and take in account partial writes
      while (bytesWritten < buffer.size()) {
        auto [errorCode, writeSize] = co_await _socket.async_write_some(
            asio::buffer(buffer.data() + bytesWritten,
                         buffer.size() - bytesWritten),
            asio::as_tuple(asio::use_awaitable));

        // check the global stop
        if ((co_await asio::this_coro::cancellation_state).cancelled() !=
            asio::cancellation_type::none) {
          stopInternal();
          co_return;
        }

        // handle errors if there are any
        if (errorCode) {
          handleError(errorCode);
          co_return;
        }

        // update the bytes written
        bytesWritten += writeSize;
      }
    }
  }

  /// @brief Handle the asio errors
  auto handleError(asio::error_code errorCode) -> void {
    if (errorCode == asio::error::operation_aborted) {
      // global stop
      std::print("Read coroutine was stopped externally\n");
    } else if (errorCode == asio::error::eof) {
      // connection closed
      std::print("Connection closed\n");
    } else {
      // other read errors
      std::print("Read error: {}\n", errorCode.message());
    }

    stopInternal();
  }

  /// @brief This function is supposed to report missed heartbeats upstream to
  /// the application layer, which should take the appropriate actions
  auto handleMissedHeartbeat() -> void {
    // TODO:
    std::print("Missed heartbeat is not handled\n");
  }

  /// @brief Close the socket to stop both coroutines
  auto stopInternal() -> void { _socket.close(); }

  /// @brief The message layer read parser
  DummyReadParser _reader;

  /// @brief The connected socket
  asio::ip::tcp::socket _socket;

  /// @brief Size for the temporary read buffer
  static constexpr std::size_t kReadBufferSize{4096};

  /// @brief The signals to stop the coroutines
  asio::cancellation_signal _readSignal;
  asio::cancellation_signal _writeSignal;

  /// @brief Size for the write channel
  static constexpr std::size_t kWriteChannelSize{4096};

  /// @brief Read heartbeat timeout
  static constexpr std::chrono::seconds kHeartbeatTimeout{5};

  /// @brief The write channel
  asio::experimental::concurrent_channel<void(asio::error_code,
                                              std::vector<std::byte>)>
      _writeChannel;
};
}  // namespace connection