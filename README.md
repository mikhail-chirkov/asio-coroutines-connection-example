# asio-coroutines-connection-example

C++23 example connection with asio-based coroutines. The setup implements the connection layer (below application and message layers) that reads/writes raw data from/to the socket. It includes the connection class and a simple test server application.

- Read coroutine provides raw data to the upstream message layer
- Write coroutine consumes raw data from the upstream message layer (thread-safe asio channel)
- Both coroutines support global interrupt

# Tested on
- Linux
- gcc (GCC) 15.1.1
- C++23
- CMake 4.0.3
