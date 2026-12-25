# Optional CMake hooks for mod-twow-barbershop.
#
# Most modules do not need custom CMake here. Source files under src/ are discovered automatically,
# conf/*.conf.dist files are copied automatically, and Addmod_twow_barbershopScripts() is invoked by the
# generated module loader.
#
# This file is included twice:
#   TORTOISE_MODULE_CMAKE_PHASE=DISCOVERY
#   TORTOISE_MODULE_CMAKE_PHASE=POST_TARGETS
#
# Use TW_* helpers for compatibility with this core's module system. Do not use AzerothCore AC_* names.

if(TORTOISE_MODULE_CMAKE_PHASE STREQUAL "DISCOVERY")
  # Example for legacy-style extra script sources:
  # TW_ADD_SCRIPTS("${CMAKE_CURRENT_LIST_DIR}/src/legacy")
  # TW_ADD_SCRIPT_LOADER(mod_twow_barbershop "legacy_loader.h")
elseif(TORTOISE_MODULE_CMAKE_PHASE STREQUAL "POST_TARGETS")
  # When the core already provides BarbershopMgr, the module delegates the
  # TW_BARBERSHOP protocol and the native chair (105180) to it instead of
  # installing duplicate addon hooks.
  if(TORTOISE_CURRENT_MODULE_LINKAGE STREQUAL "dynamic")
    GetModuleProjectName("${TORTOISE_CURRENT_MODULE}" MOD_TWOW_BARBERSHOP_TARGET)
  else()
    set(MOD_TWOW_BARBERSHOP_TARGET modules)
  endif()

  if(TARGET "${MOD_TWOW_BARBERSHOP_TARGET}" AND
     EXISTS "${CMAKE_SOURCE_DIR}/src/game/BarbershopMgr.h" AND
     EXISTS "${CMAKE_SOURCE_DIR}/src/game/BarbershopMgr.cpp")
    if(TORTOISE_CURRENT_MODULE_LINKAGE STREQUAL "dynamic")
      target_compile_definitions("${MOD_TWOW_BARBERSHOP_TARGET}" PRIVATE
        MOD_TWOW_BARBERSHOP_HAS_CORE_MANAGER=1)
    else()
      # Scope the definition to this module's source files only; the shared
      # `modules` static target also compiles every other enabled module.
      GetPathToModuleSource("${TORTOISE_CURRENT_MODULE}" MOD_TWOW_BARBERSHOP_SOURCE_DIR)
      CollectModuleSourceFiles("${MOD_TWOW_BARBERSHOP_SOURCE_DIR}" MOD_TWOW_BARBERSHOP_SOURCES)
      if(MOD_TWOW_BARBERSHOP_SOURCES)
        set_source_files_properties(${MOD_TWOW_BARBERSHOP_SOURCES} PROPERTIES
          COMPILE_DEFINITIONS "MOD_TWOW_BARBERSHOP_HAS_CORE_MANAGER=1")
      endif()
    endif()
    message(STATUS "[mod-twow-barbershop] Core BarbershopMgr found; duplicate TW_BARBERSHOP hooks disabled.")
  endif()
endif()

# NOTE: Compilation is handled exclusively by the operator/user.
# Any optional test targets or standalone builds should be OFF by default.
