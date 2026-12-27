function(configure_coingecko_key project_root generated_dir)
    set(api_key "")
    set(env_file "${project_root}/.env")

    if(EXISTS "${env_file}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${env_file}")
        file(STRINGS "${env_file}" api_key_line
            REGEX "^[ \t]*COINGECKO_API_KEY[ \t]*=" LIMIT_COUNT 1)
        if(api_key_line)
            string(REGEX REPLACE "^[ \t]*COINGECKO_API_KEY[ \t]*=[ \t]*" ""
                api_key "${api_key_line}")
            string(STRIP "${api_key}" api_key)

            if(api_key MATCHES "^\"(.*)\"$")
                set(api_key "${CMAKE_MATCH_1}")
            elseif(api_key MATCHES "^'(.*)'$")
                set(api_key "${CMAKE_MATCH_1}")
            endif()

            if(api_key AND NOT api_key MATCHES "^[A-Za-z0-9_-]+$")
                message(FATAL_ERROR
                    "COINGECKO_API_KEY in .env must contain only letters, digits, '_' or '-'.")
            endif()
        endif()
    endif()

    file(MAKE_DIRECTORY "${generated_dir}")
    configure_file(
        "${project_root}/cmake/coingecko_config.h.in"
        "${generated_dir}/coingecko_config.h"
        @ONLY)
endfunction()
