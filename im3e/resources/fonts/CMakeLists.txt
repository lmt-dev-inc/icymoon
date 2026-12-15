# Roboto font, with its license (SIL Open Font License), which must be distributed with it
set(srcFiles "Roboto-Regular.ttf" "OFL.txt")
set(dstFolder "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/fonts")

file(MAKE_DIRECTORY ${dstFolder})

set(dstPaths "")
foreach(srcFile IN LISTS srcFiles)
  set(srcPath "${CMAKE_CURRENT_SOURCE_DIR}/${srcFile}")
  set(dstPath "${dstFolder}/${srcFile}")
  list(APPEND dstPaths "${dstPath}")

  # The copy is an output of a custom command, so it only runs when the file changes
  add_custom_command(
    OUTPUT
      "${dstPath}"
    COMMAND
      ${CMAKE_COMMAND} -E copy_if_different "${srcPath}" "${dstPath}"
    DEPENDS
      "${srcPath}"
    COMMENT
      "Copying \"${srcFile}\" to \"${dstFolder}\""
  )
endforeach()

add_custom_target(im3e_resources_fonts
  DEPENDS
    ${dstPaths}
)

add_dependencies(im3e_resources im3e_resources_fonts)
