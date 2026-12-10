# Embed the exact same immutable bytes in Mach-O, Linux ELF and Xtensa ELF.
function(fold_embed symbol input output_var)
    # ESP-IDF first evaluates component declarations in cmake -P mode.
    if(CMAKE_SCRIPT_MODE_FILE)
        set(${output_var} "" PARENT_SCOPE)
        return()
    endif()
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${symbol}.S")
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/asset.S.in" "${output}" @ONLY)
    set_source_files_properties("${output}" PROPERTIES OBJECT_DEPENDS "${input}")
    set(${output_var} "${output}" PARENT_SCOPE)
endfunction()
