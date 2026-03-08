# SPDX-License-Identifier: Apache-2.0

if(CONFIG_USER_AES_256_GCM)
zephyr_include_directories(
    .
    
)
target_sources(app PRIVATE aes_256_gcm.c)

endif()
