execute_process(COMMAND "${player}" "${rom}" --debug
    INPUT_FILE "${commands}" OUTPUT_VARIABLE trace RESULT_VARIABLE status)
if(NOT status EQUAL 0 OR NOT trace MATCHES "V0=28 V1=10 V2=[0-9A-F]+ V3=[0-9A-F]+ V4=01")
    message(FATAL_ERROR "Player did not collect the first target:\n${trace}")
endif()
