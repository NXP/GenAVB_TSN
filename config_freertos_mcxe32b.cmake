if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/local_config_${TARGET}.cmake)
  include(local_config_${TARGET}.cmake)
endif()

if(NOT CMAKE_TOOLCHAIN_FILE)
  message(FATAL_ERROR "No toolchain specified, make sure the correct one is selected")
else()
  message(STATUS "Toolchain: ${CMAKE_TOOLCHAIN_FILE}")
endif()

set(TARGET_OS rtos)
set(TARGET_ARCH armv7m)

if(NOT DEFINED MCUX_SDK)
  message(FATAL_ERROR "Undefined MCUX_SDK")
endif()

if(NOT DEFINED RTOS_APPS)
  message(FATAL_ERROR "Undefined RTOS_APPS")
endif()

if(NOT DEFINED RTOS_ABSTRACTION_LAYER_DIR)
  message(FATAL_ERROR "Undefined RTOS_ABSTRACTION_LAYER_DIR")
endif()

# Since MCUXpresso SDK 26.06, the FreeRTOS kernel sources moved from
# freertos-kernel to freertos-kernel-upstream (freertos-kernel now only
# holds the thin NXP integration layer). Fall back to the old path for
# backward compatibility with older SDKs.
if(EXISTS ${MCUX_SDK}/rtos/freertos/freertos-kernel-upstream)
  set(RTOS_DIR ${MCUX_SDK}/rtos/freertos/freertos-kernel-upstream)
else()
  set(RTOS_DIR ${MCUX_SDK}/rtos/freertos/freertos-kernel)
endif()
set(FREERTOS_PORT GCC/ARM_CM4F)
if(NOT DEFINED FREERTOS_CONFIG_INCLUDES)
set(FREERTOS_CONFIG_INCLUDES ${RTOS_APPS}/boards/frdmmcxe32b/demo_apps/avb_tsn/common/ ${RTOS_APPS}/devices/MCXE3X/common ${RTOS_APPS}/boards/src/demo_apps)
endif()
if(NOT DEFINED APP_GENAVB_SDK_INCLUDE)
set(APP_GENAVB_SDK_INCLUDE ${RTOS_APPS}/boards/frdmmcxe32b/demo_apps/avb_tsn/common/ ${RTOS_APPS}/devices/MCXE3X/common)
endif()

set(MCUX_SDK_DEVICE_DIRS
  ${MCUX_SDK}/drivers/cache/armv7-m7
  ${MCUX_SDK}/drivers/enet_qos
  ${MCUX_SDK}/drivers/stm
  ${MCUX_SDK}/drivers/common
  ${MCUX_SDK}/components/phy
  ${MCUX_SDK}/devices/MCX/MCXE/periph6
  ${MCUX_SDK}/devices/MCX/MCXE/MCXE31B/drivers
  ${MCUX_SDK}/devices/MCX/MCXE/MCXE32B/drivers
  ${MCUX_SDK}/devices/MCX/MCXE/MCXE32B
)
set(MCUX_SDK_TARGET_DIRS ${MCUX_SDK}/arch/arm/CMSIS/Core/Include)

set(INCLUDE_DIR usr/include)

add_compile_definitions(CPU_MCXE32BMPB_cm7_core0 ENET_ENHANCEDBUFFERDESCRIPTOR_MODE)
add_compile_options(-Wall -g -Werror -Wpointer-arith -std=c99 -Wdeclaration-after-statement -DFSL_ETH_ENABLE_CACHE_CONTROL)
add_compile_options(-Os -mthumb -mcpu=cortex-m7 -mfloat-abi=hard -mfpu=fpv5-sp-d16)
# Disable the -Wmaybe-uninitialized warning that is generating false positives, which combined
# with -Werror causes compilation to fail. The false positives were first observed when using
# the -Os optimization flag and armgcc 13.2.
add_compile_options(-Wno-maybe-uninitialized)

# Disable the -Wdeclaration-after-statement warning as a workaround due to changes in the SDK 25.12
# cache driver which adds declarations after statement within their functions, causing warnings treated
# as errors in the standalone build.
add_compile_options(-Wno-declaration-after-statement)
