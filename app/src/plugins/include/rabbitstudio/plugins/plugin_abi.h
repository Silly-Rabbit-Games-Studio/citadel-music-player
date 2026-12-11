#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RabbitHostServices {
    uint32_t host_api_version;
    void* opaque;
} RabbitHostServices;

typedef struct RabbitPluginApi {
    uint32_t api_version;
    const char* plugin_id;
    void (*shutdown)(void* opaque);
    void* opaque;
} RabbitPluginApi;

typedef RabbitPluginApi (*rabbit_plugin_init_fn)(uint32_t host_api_version,
                                                  const RabbitHostServices* services);

#ifdef __cplusplus
}
#endif
