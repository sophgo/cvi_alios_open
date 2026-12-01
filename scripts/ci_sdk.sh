#!/bin/bash

# Exit whatever error happens
set -e

# Get build CI time
CI_TIME=$(date '+%Y-%m-%d')

# Get CI tag which include commit SHA & Count
CI_COMMIT_SHA=$(git rev-parse --short HEAD)
CI_COMMIT_COUNT=$(git rev-list HEAD --count)

# SDK top directory path
SDK_TOP_DIR=$(pwd)

# Get solution path
SDK_SOLUTION_PATH=${SDK_TOP_DIR}/solutions

# Get CI script path
CI_SHELL_DIR=${SDK_TOP_DIR}/scripts

# CI source file path
CI_SOURCE_DEFAULT_FILE="${CI_SHELL_DIR}/ci.source"
CI_SOURCE_FILE=""
if [ -n "$1" ]; then
    CI_SOURCE_FILE="$1"
fi

# Load source file used by CI
ci_load_cfg()
{
    pushd "${CI_SHELL_DIR}"
    if [ -f "${CI_SOURCE_FILE}" ]; then
        source "${CI_SOURCE_FILE}"
    else
        source "${CI_SOURCE_DEFAULT_FILE}"
    fi
    popd
}

ci_buil_project()
{
    local solution=$1
    local project=$2
    local chip=$3
    local exec_cmd=""
    local clean_cmd=""

	if [ "${project}" != "" ] ; then
        # Solution's project is specified
		exec_cmd="make ${solution} PROJECT=${project} CHIP_ARCH=${chip}"
		clean_cmd="make clean ${solution} PROJECT=${project} CHIP_ARCH=${chip}"
	else
		exec_cmd="make ${solution}"
        clean_cmd="make clean ${solution}"
	fi

    echo "${exec_cmd}"
	if ! ${exec_cmd}; then
		echo "${exec_cmd} fail!"
		exit 1
	fi

    echo "${clean_cmd}"
	if ! ${clean_cmd}; then
		echo "${clean_cmd} fail!"
		exit 1
	fi
}

ci_build_turnkey()
{
    pushd "${SDK_TOP_DIR}"



    local ci_turnkey_solution=""
    local ci_turnkey_project=""
    local ci_turnkey_chip=""

    echo y | yoc init
    yoc --version

    # update tdl sdk
    git submodule update --init

    # Traverse turnkey solutions and build
    for index in "${!CI_SOLUTION_ARRAY[@]}"
    do
        ci_turnkey_solution=${CI_SOLUTION_ARRAY[${index}]}
        ci_turnkey_project=${CI_PROJECT_ARRAY[${index}]}
        ci_turnkey_chip=${CI_CHIP_ARRAY[${index}]}
        ci_buil_project "${ci_turnkey_solution}" "${ci_turnkey_project}" "${ci_turnkey_chip}"
    done

    popd
}


ci_load_cfg
ci_build_turnkey