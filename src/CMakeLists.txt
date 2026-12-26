file(GLOB APP_SOURCES ${CMAKE_SOURCE_DIR}/src/*.cpp ${CMAKE_SOURCE_DIR}/src/fonts/*.cpp)
idf_component_register(SRCS ${APP_SOURCES} INCLUDE_DIRS "." "../include")
