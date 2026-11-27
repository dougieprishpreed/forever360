# Console probe A (docs/PLAN.md, M1). Configure with -DLIFTED_SOURCE=<work/probe_a/lifted_002537B0.cpp> and
# -DFUNC_NAME=func_002537B0 (tools/xsdk/build_probe_a.sh does both).
cmake_minimum_required(VERSION 3.25)
project(probe_a C CXX ASM)

add_executable(probe_a main.c glue.cpp rehost.S)
set_target_properties(probe_a PROPERTIES C_STANDARD 17 C_EXTENSIONS ON CXX_STANDARD 20 CXX_EXTENSIONS ON)
target_compile_options(probe_a PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra -Werror>
	$<$<COMPILE_LANGUAGE:C,CXX>:-O2 -fno-branch-count-reg -fsigned-char>)
target_compile_definitions(probe_a PRIVATE LIFTED_SOURCE="${LIFTED_SOURCE}" FUNC_NAME=${FUNC_NAME})
xsdk_add_xex(probe_a)
