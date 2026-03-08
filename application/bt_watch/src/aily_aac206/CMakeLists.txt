# SPDX-License-Identifier: Apache-2.0

# 添加编译选项
zephyr_compile_options(
	# -Wall 
	# -Wextra 
	# -Wconversion 
	# -pedantic 
	# -std=c90
	# -Werror
	# -Wmissing-prototypes 
	# -fstack-usage 
	# -fpic 
	-fdata-sections
	-ffunction-sections
	-Os
	# -g
)

# 添加宏定义
zephyr_compile_definitions(
	CPU_FREQUENCY=1400000000
	EXTRACT_WINDOW_UTILIZATION=50
	NDP_DNN_MAX_OUTPUTS=16
	PARSE_MAX_BUFFER_SIZE=256
	EXCLUDE_SYNTIANT_CORE_1
	CORE2=Y
	NDP_TARGET=120
	EXCLUDE_NDP115
)

zephyr_include_directories(.)
zephyr_include_directories(include)

target_sources(app PRIVATE src/syntiant_ndp.c)
target_sources(app PRIVATE src/syntiant_portability.c)
target_sources(app PRIVATE src/checksum.c)
target_sources(app PRIVATE src/syntiant_package.c)
target_sources(app PRIVATE src/syntiant_ndp_error.c)
target_sources(app PRIVATE src/syntiant_ndp120.c)
target_sources(app PRIVATE src/syntiant_ndp120_mailbox.c)
target_sources(app PRIVATE src/syntiant_ndp120_ph.c)
target_sources(app PRIVATE src/syntiant_ndp_common_config.c)
target_sources(app PRIVATE src/syntiant_ndp120_config_misc.c)
target_sources(app PRIVATE src/syntiant_ndp120_config.c)
target_sources(app PRIVATE aily_aac206.c)
