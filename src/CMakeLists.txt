file(GLOB APP_SOURCES ${CMAKE_SOURCE_DIR}/src/*.cpp)
idf_component_register(SRCS ${APP_SOURCES} INCLUDE_DIRS "." "../include")
