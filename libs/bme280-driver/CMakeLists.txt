add_library(bme280_driver STATIC bme280-driver.c)
target_compile_features(bme280_driver PUBLIC c_std_11)
target_include_directories(bme280_driver PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
