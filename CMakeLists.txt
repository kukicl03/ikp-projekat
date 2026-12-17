cmake_minimum_required(VERSION 3.21)
project(IKP25 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(structures STATIC
    structures/Message.h
    structures/BufferPool.h
    structures/BufferPool.cpp)
target_include_directories(structures PUBLIC structures)

add_library(reliable_udp STATIC
    protocol/ReceiveWindow.h
    protocol/ReceiveWindow.cpp
    protocol/Config.h
    protocol/Config.cpp
    protocol/Packet.h
    protocol/Packet.cpp
    protocol/SendWindow.h
    protocol/SendWindow.cpp)
target_include_directories(reliable_udp PUBLIC protocol)
target_link_libraries(reliable_udp PUBLIC structures)

enable_testing()
add_executable(pool_tests tests/BufferPoolTests.cpp)
target_link_libraries(pool_tests PRIVATE structures)
add_test(NAME buffer_pool COMMAND pool_tests)

add_executable(config_tests tests/ConfigTests.cpp)
target_link_libraries(config_tests PRIVATE reliable_udp)
add_test(NAME protocol_config COMMAND config_tests)

add_executable(receive_window_tests tests/ReceiveWindowTests.cpp)
target_link_libraries(receive_window_tests PRIVATE reliable_udp)
add_test(NAME receive_window COMMAND receive_window_tests)

add_executable(packet_tests tests/PacketTests.cpp)
target_link_libraries(packet_tests PRIVATE reliable_udp)
add_test(NAME packet_format COMMAND packet_tests)

add_executable(send_window_tests tests/SendWindowTests.cpp)
target_link_libraries(send_window_tests PRIVATE reliable_udp)
add_test(NAME send_window COMMAND send_window_tests)

add_executable(protocol_integration_tests tests/ProtocolIntegrationTests.cpp)
target_link_libraries(protocol_integration_tests PRIVATE reliable_udp)
add_test(NAME protocol_integration COMMAND protocol_integration_tests)
set_tests_properties(protocol_integration PROPERTIES TIMEOUT 30)

if(WIN32)
    target_sources(structures PRIVATE
        structures/MessageQueue.h
        structures/MessageQueue.cpp)
    target_compile_definitions(structures PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)

    add_executable(queue_tests tests/MessageQueueTests.cpp)
    target_link_libraries(queue_tests PRIVATE structures)
    add_test(NAME message_queue COMMAND queue_tests)
    set_tests_properties(message_queue PROPERTIES TIMEOUT 10)

    add_library(network STATIC
        network/UdpSocket.h
        network/UdpSocket.cpp)
    target_include_directories(network PUBLIC network)
    target_compile_definitions(network PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(network PUBLIC ws2_32)
    target_sources(reliable_udp PRIVATE
        protocol/Receiver.h
        protocol/Receiver.cpp)
    target_link_libraries(reliable_udp PUBLIC network)

    foreach(app IN ITEMS sender receiver)
        add_executable(${app} ${app}/main.cpp)
        target_link_libraries(${app} PRIVATE reliable_udp)
    endforeach()
    target_sources(sender PRIVATE sender/Transfer.cpp sender/Transfer.h)
    target_link_libraries(sender PRIVATE bcrypt)
    target_sources(receiver PRIVATE receiver/Output.cpp receiver/Output.h)
    if(MINGW)
        target_link_options(sender PRIVATE -municode)
        target_link_options(receiver PRIVATE -municode)
    endif()
    add_test(NAME sender_startup COMMAND sender --check)
    add_test(NAME receiver_startup COMMAND receiver --check)

    add_executable(socket_tests tests/UdpSocketTests.cpp)
    target_link_libraries(socket_tests PRIVATE network)
    add_test(NAME udp_loopback COMMAND socket_tests)

    add_executable(receiver_tests tests/ReceiverTests.cpp receiver/Output.cpp)
    target_include_directories(receiver_tests PRIVATE receiver)
    target_link_libraries(receiver_tests PRIVATE reliable_udp)
    add_test(NAME receiver_loopback COMMAND receiver_tests)

    add_executable(sender_tests tests/SenderTests.cpp)
    target_link_libraries(sender_tests PRIVATE reliable_udp)
    if(MINGW)
        target_link_options(sender_tests PRIVATE -municode)
    endif()
    add_test(NAME sender_loopback COMMAND sender_tests $<TARGET_FILE:sender>)
    set_tests_properties(sender_loopback PROPERTIES TIMEOUT 25)

    add_executable(udp_batch tests/UdpBatch.cpp sender/Transfer.cpp)
    target_include_directories(udp_batch PRIVATE sender)
    target_link_libraries(udp_batch PRIVATE reliable_udp bcrypt)
    add_test(NAME udp_batch_10000 COMMAND udp_batch --count 10000 --bytes 64)
    set_tests_properties(udp_batch_10000 PROPERTIES TIMEOUT 60)

    set_tests_properties(udp_loopback sender_startup receiver_startup receiver_loopback
        PROPERTIES TIMEOUT 10)
else()
    message(STATUS "Only the portable tests are available. WinSock2 requires Windows.")
endif()
