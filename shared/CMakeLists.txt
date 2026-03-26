add_library(TorqueShared INTERFACE)

target_include_directories(TorqueShared
    INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(TorqueShared
    INTERFACE
    nlohmann_json::nlohmann_json
)
