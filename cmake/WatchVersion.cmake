find_program(watch_git git)
set(version "v0.4.0")
set(commit "N/A")
set(worktree "N/A")
if(watch_git)
    execute_process(COMMAND "${watch_git}" rev-parse --short=8 HEAD
        WORKING_DIRECTORY "${root}" OUTPUT_VARIABLE actual_commit
        RESULT_VARIABLE git_result OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(git_result EQUAL 0 AND actual_commit MATCHES "^[0-9a-f]+$")
        set(commit "${actual_commit}")
        execute_process(COMMAND "${watch_git}" describe --tags --abbrev=0
            WORKING_DIRECTORY "${root}" OUTPUT_VARIABLE tag
            OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(tag MATCHES "^v[0-9]+\\.[0-9]+\\.[0-9]+$")
            set(version "${tag}")
        endif()
        execute_process(COMMAND "${watch_git}" status --porcelain
            WORKING_DIRECTORY "${root}" OUTPUT_VARIABLE changes
            RESULT_VARIABLE status_result OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(status_result EQUAL 0)
            if(changes STREQUAL "")
                set(worktree "Clean")
            else()
                set(worktree "Modified")
            endif()
        endif()
    endif()
endif()
file(CONFIGURE OUTPUT "${output}" CONTENT
"#define WATCH_VERSION \"@version@\"
#define WATCH_COMMIT \"@commit@\"
#define WATCH_WORKTREE \"@worktree@\"
#define WATCH_BUILD \"@build@\"
" @ONLY)
