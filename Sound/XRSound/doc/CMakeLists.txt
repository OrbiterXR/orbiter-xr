## XRSound User Manual: Markdown chapters assembled into a PDF by pandoc + pdflatex

# winget installs pandoc per user and the MSI per machine; neither is guaranteed to be on PATH in an open shell
find_program(PANDOC_EXECUTABLE pandoc
  PATHS "$ENV{LOCALAPPDATA}/Pandoc" "$ENV{ProgramFiles}/Pandoc"
  REQUIRED
)
if(NOT PDFLATEX_COMPILER)
  message(FATAL_ERROR "pdflatex not found; the XRSound User Manual needs a LaTeX distribution such as MiKTeX.")
endif()

# GLOB sorts its result, so the two-digit filename prefix sets the chapter order
file(GLOB manual_pages CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/[0-9][0-9]-*.md)
file(GLOB manual_images CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/images/*)
set(manual_metadata ${CMAKE_CURRENT_SOURCE_DIR}/metadata.yaml)
set(manual_filter ${CMAKE_CURRENT_SOURCE_DIR}/manual.lua)
set(manual_pdf "${ORBITER_BINARY_DOC_DIR}/XRSound User Manual.pdf")

add_custom_command(
  OUTPUT ${manual_pdf}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${ORBITER_BINARY_DOC_DIR}
  COMMAND ${PANDOC_EXECUTABLE}
    --from=markdown
    --metadata-file=${manual_metadata}
    --lua-filter=${manual_filter}
    --pdf-engine=${PDFLATEX_COMPILER}
    --resource-path=${CMAKE_CURRENT_SOURCE_DIR}
    --output=${manual_pdf}
    ${manual_pages}
  DEPENDS ${manual_pages} ${manual_images} ${manual_metadata} ${manual_filter}
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  JOB_POOL latex
  VERBATIM
)
add_custom_target(XRSoundManual ALL
  DEPENDS ${manual_pdf}
)
set_target_properties(XRSoundManual
  PROPERTIES
  FOLDER Doc
)
install(FILES ${manual_pdf}
  DESTINATION ${ORBITER_INSTALL_DOC_DIR}
)
