cmake_minimum_required(VERSION 3.16)
get_filename_component(project_parent "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)
# Keep ESP-IDF and RainMaker version probes inside this standalone project.
set(ENV{GIT_CEILING_DIRECTORIES} "${project_parent}")
set(PROJECT_VER "1.0.0")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(baby_monitor)

# PlatformIO discovers embedded files before ESP-IDF downloads managed components.
# Generate the RainMaker certificate assembly once those components are available.
idf_component_get_property(rainmaker_dir espressif__esp_rainmaker COMPONENT_DIR)
foreach(cert IN ITEMS rmaker_mqtt_server.crt rmaker_claim_service_server.crt rmaker_ota_server.crt)
    set(cert_file "${rainmaker_dir}/server_certs/${cert}")
    set(assembly "${CMAKE_BINARY_DIR}/${cert}.S")
    if("${cert_file}" IS_NEWER_THAN "${assembly}")
        execute_process(
            COMMAND "${CMAKE_COMMAND}"
                "-DDATA_FILE=${cert_file}" "-DSOURCE_FILE=${assembly}" -DFILE_TYPE=TEXT
                -P "$ENV{IDF_PATH}/tools/cmake/scripts/data_file_embed_asm.cmake"
            RESULT_VARIABLE embed_status)
        if(NOT embed_status EQUAL 0)
            message(FATAL_ERROR "Could not embed RainMaker certificate ${cert}")
        endif()
    endif()
endforeach()
