if(NOT SOURCE OR NOT DEST OR NOT EXISTS "${SOURCE}/Language.txt")
  message(FATAL_ERROR "Provide SOURCE with RailSim2 data and a new DEST directory")
endif()
if(EXISTS "${DEST}")
  message(FATAL_ERROR "Refusing to replace existing game data in ${DEST}")
endif()
file(COPY "${SOURCE}/" DESTINATION "${DEST}"
  PATTERN "RailSim2.exe" EXCLUDE
  PATTERN "Config.txt" EXCLUDE
  PATTERN "rs2_roundtrip_out.rs2" EXCLUDE)
