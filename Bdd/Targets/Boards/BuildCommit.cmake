# The commit an image is built from, for its banner.
#
#   bdd_board_build_commit(<output> <directory in the repository>)
#
# The commit goes into the banner, so the checklist can tell which build is on
# the board. It is the commit checked out, which on a pull request is CI's
# merge of the branch into main. It is read at configure time, which in CI is
# every build. A tree with a tracked file changed since that commit is marked
# "-dirty", because the image is then not a build of the commit it names.
function(bdd_board_build_commit output directory)
    find_package(Git QUIET)
    set(commit "unknown")
    if(GIT_EXECUTABLE)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" -C "${directory}" rev-parse --short=10 HEAD
            OUTPUT_VARIABLE head OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE head_result ERROR_QUIET)
        if(head_result EQUAL 0)
            set(commit "${head}")
            execute_process(
                COMMAND "${GIT_EXECUTABLE}" -C "${directory}" status --porcelain --untracked-files=no
                OUTPUT_VARIABLE changes OUTPUT_STRIP_TRAILING_WHITESPACE
                RESULT_VARIABLE changes_result ERROR_QUIET)
            if(NOT changes_result EQUAL 0 OR changes)
                string(APPEND commit "-dirty")
            endif()
        endif()
    endif()
    set(${output} "${commit}" PARENT_SCOPE)
endfunction()
