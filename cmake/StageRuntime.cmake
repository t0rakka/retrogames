# The HBS tools pack a directory recursively. Keep editing inputs out of releases.
if(NOT IS_DIRECTORY "${game}/data" OR NOT stage)
    message(FATAL_ERROR "Missing data. Run python tools/data.py pull at the repository root.")
endif()
file(REMOVE_RECURSE "${stage}/data")
file(COPY "${game}/data" DESTINATION "${stage}" PATTERN "inputs" EXCLUDE)
