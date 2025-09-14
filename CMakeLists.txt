cmake_minimum_required(VERSION 3.16)
project(crypto_app)

set(CMAKE_CXX_STANDARD 20)

find_package(Poco REQUIRED COMPONENTS Foundation Net Util JSON Crypto)
find_package(OpenSSL REQUIRED)

add_executable(crypto_app src/main.cpp)

target_link_libraries(crypto_app PRIVATE
        Poco::Net
        Poco::JSON
        Poco::Crypto
        Poco::Util
)
target_link_libraries(crypto_app PRIVATE OpenSSL::SSL OpenSSL::Crypto)



