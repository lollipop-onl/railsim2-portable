# The roundtrip harness discovers plugins by directory name. Keep all IDs
# except the station plugins, including their default fallback MM02.
file(COPY "${SOURCE}/" DESTINATION "${WORK}"
  FILES_MATCHING PATTERN "Sample.rs2" PATTERN "Station" EXCLUDE)
set(input "${WORK}/Layout/Sample.rs2")
set(output "${WORK}/Layout/missing_station.rs2")
set(report "${WORK}/LackPlugin.txt")
file(REMOVE "${report}" "${output}")
execute_process(COMMAND "${EXE}" "${input}" "${output}"
  RESULT_VARIABLE result ERROR_VARIABLE errors)
# The harness logs ErrorDialog and continues to Save. CheckPluginID writes
# an empty string for each missing plugin, giving an expected byte diff.
if(NOT result STREQUAL "1" OR NOT EXISTS "${report}" OR NOT EXISTS "${output}")
  message(FATAL_ERROR "Missing station load returned ${result}. ${errors}")
endif()
file(READ "${report}" missing)
if(NOT missing STREQUAL "Station\\MM02\n")
  message(FATAL_ERROR "Unexpected missing plugin report: ${missing}")
endif()
file(READ "${input}" original)
file(READ "${output}" saved)
string(REGEX REPLACE "StationPlugin = \"[^\"]+\";" "StationPlugin = \"\";" expected "${original}")
if(NOT saved STREQUAL expected)
  message(FATAL_ERROR "Restoring without station plugins changed other layout data")
endif()
