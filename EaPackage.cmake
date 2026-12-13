function(ea_package package)
    set(src "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    add_executable(EaStorePlugin "${src}/main.cpp")
    target_link_libraries(EaStorePlugin PRIVATE Qt6::Core Qt6::Network)
    target_compile_features(EaStorePlugin PRIVATE cxx_std_17)
    set_target_properties(EaStorePlugin PROPERTIES OUTPUT_NAME plugin RUNTIME_OUTPUT_DIRECTORY "${package}")
    add_custom_target(EaPackage ALL
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${src}/manifest.json" "${package}/manifest.json"
        DEPENDS EaStorePlugin VERBATIM)
endfunction()

function(ea_distribution package destination)
    set(src "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    install(TARGETS EaStorePlugin RUNTIME DESTINATION "${destination}")
    install(FILES "${src}/manifest.json" DESTINATION "${destination}")
endfunction()
