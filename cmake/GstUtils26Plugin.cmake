# The plugin name is written once, here at the call site. It sets the file name
# (libgst<name>.so), the exported symbol and the name in the plugin descriptor.
function(add_gstutils26_plugin target name)
    if(NOT name MATCHES "^[A-Za-z_][A-Za-z0-9_]*$")
        message(FATAL_ERROR "plugin name '${name}' is not a C identifier")
    endif()
    add_library(${target} MODULE ${ARGN})
    target_link_libraries(${target} PRIVATE GstUtils26)
    target_compile_definitions(${target} PRIVATE GSTUTILS26_PLUGIN_NAME=${name})
    set_target_properties(${target} PROPERTIES
        PREFIX "lib" OUTPUT_NAME "gst${name}")
endfunction()
