set(model "${CMAKE_CURRENT_LIST_DIR}/../model")
set(sdk "${model}/edge-impulse-sdk")
if(NOT EXISTS "${model}/model-parameters/model_metadata.h"
        OR NOT EXISTS "${sdk}/classifier/ei_run_classifier.h")
    message(FATAL_ERROR "Extract the Edge Impulse C++ deployment into model/. See README.md.")
endif()
file(GLOB_RECURSE inference
    "${sdk}/dsp/*.cpp"
    "${sdk}/tensorflow/*.cpp"
    "${sdk}/tensorflow/*.cc"
    "${sdk}/tensorflow/*.c"
    "${model}/tflite-model/*.cpp")
list(FILTER inference EXCLUDE REGEX "/(micro/kernels|kernels/custom)/")

# EON deployment v2 registers these kernels in its generated model.
set(kernels "${sdk}/tensorflow/lite/micro/kernels")
foreach(kernel IN ITEMS reshape conv conv_common pooling pooling_common
                        fully_connected fully_connected_common softmax softmax_common
                        kernel_util_micro micro_tensor_utils)
    list(APPEND inference "${kernels}/${kernel}.cc")
endforeach()

idf_component_register(
    SRCS "main.cpp" "AppAudio.cpp" "AppRmaker.cpp" ${inference}
         "${sdk}/porting/espressif/ei_classifier_porting.cpp"
    INCLUDE_DIRS "../include"
    PRIV_INCLUDE_DIRS "${model}" "${sdk}"
    PRIV_REQUIRES esp_driver_i2s esp_timer esp_rainmaker rmaker_app_network nvs_flash)
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    EI_PORTING_ESPRESSIF=1 EIDSP_USE_ESP_DSP=0 EI_CLASSIFIER_TFLITE_ENABLE_ESP_NN=0)
target_compile_options(${COMPONENT_LIB} PRIVATE -O3)
set_source_files_properties(AppAudio.cpp PROPERTIES
    COMPILE_OPTIONS "-fno-strict-aliasing;-Wno-error=maybe-uninitialized;-Wno-error=missing-field-initializers")
# Older Edge Impulse exports use the pre-ESP-IDF 5 FreeRTOS tick macro.
set_source_files_properties("${sdk}/porting/espressif/ei_classifier_porting.cpp" PROPERTIES
    COMPILE_DEFINITIONS "portTICK_RATE_MS=portTICK_PERIOD_MS")
