# SPDX-License-Identifier: MIT
# Conserver l'identité de construction du fournisseur. Une autre identité
# n'est admise que si le consommateur verrouille le SDK et la preuve additive.
function(ps4_kit_require_compatible_sdk sdk built_manifest)
  if(NOT IS_ABSOLUTE "${sdk}" OR NOT EXISTS "${sdk}/sdk-manifest.json")
    message(FATAL_ERROR "SDK fournisseur explicite requis")
  endif()
  file(SHA256 "${sdk}/sdk-manifest.json" candidate_manifest)
  if(candidate_manifest STREQUAL built_manifest)
    return()
  endif()
  if(NOT DEFINED PS4_KIT_EXPECTED_MANIFEST_SHA256 OR
     NOT candidate_manifest STREQUAL PS4_KIT_EXPECTED_MANIFEST_SHA256 OR
     NOT IS_ABSOLUTE "${PS4_KIT_ADDITIVE_PROOF}" OR
     NOT DEFINED PS4_KIT_ADDITIVE_PROOF_SHA256)
    message(FATAL_ERROR "SDK fournisseur différent, preuve additive verrouillée requise")
  endif()
  find_program(_ps4kit_host_python NAMES python3 NO_CMAKE_FIND_ROOT_PATH REQUIRED)
  execute_process(COMMAND "${_ps4kit_host_python}" -B
      "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/verify-sdk-additive.py"
      --sdk "${sdk}" --built-manifest "${built_manifest}"
      --candidate-manifest "${candidate_manifest}"
      --proof "${PS4_KIT_ADDITIVE_PROOF}"
      --proof-sha256 "${PS4_KIT_ADDITIVE_PROOF_SHA256}"
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _result ERROR_VARIABLE _detail
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT _rc EQUAL 0 OR NOT _result STREQUAL "ADDITIVE")
    message(FATAL_ERROR "Preuve additive SDK refusée : ${_detail}")
  endif()
  message(STATUS "PS4 Kit : compatibilité additive fournisseur vérifiée")
endfunction()
