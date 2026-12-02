#!/bin/bash

#osdrv prepare
if [ ${CHIP_ARCH} == "cv190x" ] ; then
	MEDIA_INCLUDE_DIR=../../../build/media/include
	INTERDRV_PATH=../../components/cvi_mmf_sdk/cv190x/cvi_osdrv
	MW_PATH=../../components/cvi_mmf_sdk/cv190x/cvi_middleware
	cp -f ${MEDIA_INCLUDE_DIR}/internal/osdrv_uapi/* ${INTERDRV_PATH}/include/common/uapi/
	cp -f ${MEDIA_INCLUDE_DIR}/internal/comm/* ${INTERDRV_PATH}/include/common/uapi/
	cp -f ${MEDIA_INCLUDE_DIR}/internal/msg/*.h ${MW_PATH}/../cvi_msg/internal_include/msg/ 2>/dev/null || true
	cp -f ${MEDIA_INCLUDE_DIR}/release/cvi_defines.h ${INTERDRV_PATH}/include/chip/${CHIP_ARCH}/uapi/defines.h
	
	cp -f ${MEDIA_INCLUDE_DIR}/release/*.h ${MW_PATH}/include
	cp -f ../../../build/media/SensorSupportList/sensor_cfg/sensor_cfg.h ${MW_PATH}/include/
	cp -f ../../../cvi_mpi/modules/efuse/include/cvi_efuse.h ${MW_PATH}/include/
	cp -f ${MEDIA_INCLUDE_DIR}/internal/mpi_uapi/*.h ${MW_PATH}/uapi
fi

# ISP header prepare (equivalent to isp/Makefile prepare_header for DUAL_OS)
if [ ${CHIP_ARCH} == "cv190x" ] ; then
	ISP_SRC_PATH=../../../cvi_mpi/modules/isp
	ISP_INC_DIR=${MW_PATH}/include/isp
	if [ -d "${ISP_SRC_PATH}" ]; then
		mkdir -p ${ISP_INC_DIR}
		cp -rf ${ISP_SRC_PATH}/include/${CHIP_ARCH} ${ISP_INC_DIR}/
		# Copy 3A_internal.h from algo module
		cp -f ${ISP_SRC_PATH}/algo/3A_internal.h ${ISP_INC_DIR}/cv190x/ 2>/dev/null || true
		# Copy cvi_ispd2.h from isp-daemon2 module
		cp -f ${ISP_SRC_PATH}/cv190x/isp-daemon2/inc/cvi_ispd2.h ${ISP_INC_DIR}/ 2>/dev/null || true
	fi
fi

# tdl_sdk check
TDL_SDK=../../components/cvi_tdl/tdl_sdk
if [ -d "$TDL_SDK" ] && [ "$(ls "$TDL_SDK")" ]; then
    echo "tdl_sdk exist! continue!"
else
    echo "tdl_sdk not exist! start git submodule update --init"
    git submodule update --init
fi

# cvi_bin autogen code generation (for cv190x)
if [ ${CHIP_ARCH} == "cv190x" ] ; then
	CVI_ALIOS_DIR=${PWD}/../..
	CVI_MPI_DIR=${CVI_ALIOS_DIR}/../cvi_mpi
	CVI_BIN_PATH=${CVI_MPI_DIR}/modules/cvi_bin
	HEAD_I_PATH=${CVI_BIN_PATH}/tmp/cvi_bin_param_header.i
	HEAD_D_PATH=${CVI_BIN_PATH}/tmp/cvi_bin_param_header.d

	pushd $CVI_BIN_PATH
	if [ ! -d tmp ]; then
		mkdir -p tmp/
	fi

	MPI_INC=${CVI_MPI_DIR}/include
	ISP_INC=${CVI_MPI_DIR}/include/isp
	VPSS_INC=${CVI_MPI_DIR}/modules/vpss/include
	MW_INC=${CVI_ALIOS_DIR}/components/cvi_mmf_sdk/cv190x/cvi_middleware/include

	if [ ! -f ${ISP_INC}/cvi_comm_isp.h ]; then
		ISP_INC=${CVI_MPI_DIR}/modules/isp/include/cv190x
	fi

	if [ ! -f ${MPI_INC}/cvi_bin.h ]; then
		MPI_INC=${CVI_ALIOS_DIR}/build/media/include/release
	fi

	gcc -E -MMD \
		-I${MPI_INC} \
		-I${ISP_INC} \
		-I${VPSS_INC} \
		-I${MW_INC} \
		-fpack-struct=8 \
		-DINDEX_STRATEGY -c ${CVI_BIN_PATH}/include/cvi_bin_param_header.h \
		-o ${HEAD_I_PATH}

	sed -i "1s|.*|${HEAD_I_PATH}: \\\\|" "${HEAD_D_PATH}"

	echo "begin generate cvi_bin autogen code..."
	if [ -f ${CVI_MPI_DIR}/modules/isp/common/toolJsonGenerator/cv190x/cvi_bin_profile.json ]; then
		python3 python/gencode.py ${HEAD_I_PATH} --profile ${CVI_MPI_DIR}/modules/isp/common/toolJsonGenerator/cv190x/cvi_bin_profile.json
		if [ ! "$?" -eq 0 ]; then
			echo "Error: generate cvi_bin fail! Exit..."
			exit 1
		fi
		cp -f ${CVI_MPI_DIR}/modules/isp/common/toolJsonGenerator/cv190x/cvi_bin_profile.json python/cvi_bin_profile.json
	else
		python3 python/gencode.py ${HEAD_I_PATH} --profile python/cvi_bin_profile.json
		if [ ! "$?" -eq 0 ]; then
			echo "Error: generate cvi_bin fail! Exit..."
			exit 1
		fi
	fi
	echo "end generate cvi_bin autogen code..."

	popd
fi

# Legacy cvi_mw_isp projects generate their PQ-tool headers before build.
# CV190x uses phobos3 cvi_mpi_cv190x and therefore opts out explicitly.
if [ "${CVI_MMW_ISP_PREBUILD:-1}" != "0" ]; then
	if [ ${CHIP_ARCH} == "cv190x" ] ; then
    	ISP_EXECSH_DIR=../../components/cvi_mmf_sdk/cv190x/cvi_middleware/cv190x_mw_isp_common/toolJsonGenerator
    	ISP_DAEMON_DIR=../../components/cvi_mmf_sdk/cv190x/cvi_middleware/cvi_mw_isp_daemon/src
    	ISP_BIN_EXECSH_DIR=../../components/cvi_mmf_sdk/cv190x/cvi_middleware/cvi_mw_isp_bin
	else
    	ISP_EXECSH_DIR=../../components/cvi_mmf_sdk/cv181x/cvi_middleware/cvi_mw_isp_common/toolJsonGenerator
    	ISP_DAEMON_DIR=../../components/cvi_mmf_sdk/cv181x/cvi_middleware/cvi_mw_isp_daemon/src
    	ISP_BIN_EXECSH_DIR=../../components/cvi_mmf_sdk/cv181x/cvi_middleware/cvi_mw_isp_bin
	fi
    ISP_PQTOOLJSON_FILE=${ISP_EXECSH_DIR}/pqtool_definition.json
    OUTPUT=pqtool_definition.json
    CVI_CHIP_ARCH=$1
    if [ ${CVI_CHIP_ARCH} == "cv181xx" ] ; then
        CVI_CHIP_ARCH=cv181x
    elif [ ${CVI_CHIP_ARCH} == "cv180xx" ] ; then
        CVI_CHIP_ARCH=cv180x
    elif [ ${CVI_CHIP_ARCH} == "cv190x" ] ; then
        CVI_CHIP_ARCH=cv190x
    fi

    if [ ${CVI_CHIP_ARCH} == "cv190x" ] ; then
        # For cv190x, generate pqtool JSON directly without relying on
        # generate_toolJson.sh's $0-based CUR_PATH resolution.
        pushd ${ISP_EXECSH_DIR}
        CUR_PATH=$(pwd)
        MW_INCLUDE_PATH=${CUR_PATH}/../../../../../cvi_alios/components/cvi_mmf_sdk/cv190x/cvi_middleware/include
        ISP_INCLUDE_PATH=${CUR_PATH}/../../include/cv190x
        RPCJSON_PATH=${CUR_PATH}/../../cv190x/isp-daemon2
        ISP_DAEMON2_SRC=${CUR_PATH}/../../cv190x/isp-daemon2/src
        HEADERLIST="$ISP_INCLUDE_PATH/cvi_comm_isp.h"
        HEADERLIST+=" $ISP_INCLUDE_PATH/cvi_comm_isp_module.h"
        HEADERLIST+=" $ISP_INCLUDE_PATH/cvi_comm_3a.h"
        HEADERLIST+=" $MW_INCLUDE_PATH/cvi_comm_sns.h"
        HEADERLIST+=" $MW_INCLUDE_PATH/cvi_comm_video.h"
        # Fill the DEVICE block of device.json the same way generate_toolJson.sh
        # does; hFile2json.py copies it verbatim into pqtool_definition.json and
        # PQtool refuses to connect when ISP_BRANCH is empty ("Version mismatch,
        # please update tool json! Current tool json is for "", but ISP branch
        # is "master").  device.json lives in the cvi_mpi/modules/isp repo, so
        # restore it afterwards to keep that tree clean.
        DEVICE_FILE=${CUR_PATH}/device.json
        ISP_BRANCH="master"
        GEN_DATE=$(date +%Y%m%d)
        ISP_GIT_DIR=$(git -C ${CUR_PATH} rev-parse --show-toplevel 2>/dev/null)
        ISP_COMMIT_ID=$(git -C ${CUR_PATH} log -n1 --pretty=format:'%h' -- . 2>/dev/null)
        ISP_CHANGE_ID=$(git -C ${CUR_PATH} log -n1 -- . 2>/dev/null | grep Change-Id: | sed 's/^.*Change-Id: //g' | cut -c1-7)
        ISP_V="(${ISP_CHANGE_ID},${ISP_COMMIT_ID})"
        [ -n "${ISP_GIT_DIR}" ] && git -C ${CUR_PATH} checkout -- device.json 2>/dev/null
        sed -i 's/"FULL_NAME": ""/"FULL_NAME": "'"${CVI_CHIP_ARCH}"'"/g' ${DEVICE_FILE}
        sed -i 's/"CODE_NAME": ""/"CODE_NAME": "'"${CVI_CHIP_ARCH}"'"/g' ${DEVICE_FILE}
        sed -i 's/"SDK_VERSION": ""/"SDK_VERSION": "'"${GEN_DATE}"'"/g' ${DEVICE_FILE}
        sed -i 's/"GENERATOR_VERSION": ""/"GENERATOR_VERSION": "'"${ISP_V}"'"/g' ${DEVICE_FILE}
        sed -i 's/"ISP_VERSION": ""/"ISP_VERSION": "'"${ISP_V}"'"/g' ${DEVICE_FILE}
        sed -i 's/"ISP_BRANCH": ""/"ISP_BRANCH": "'"${ISP_BRANCH}"'"/g' ${DEVICE_FILE}
        python3 hFile2json.py cv190x/level.json cv190x/layout.json ${RPCJSON_PATH}/rpc.json $HEADERLIST
        [ -n "${ISP_GIT_DIR}" ] && git -C ${CUR_PATH} checkout -- device.json 2>/dev/null
        if [ -f pqtool_definition.json ]; then
            xxd -i pqtool_definition.json > ${CVI_ALIOS_DIR}/components/cvi_mmf_sdk/cv190x/cvi_middleware/cv190x_mw_isp_daemon/src/cvi_pqtool_json.h
            rm -f pqtool_definition.json
            echo "Success!! generate cvi_pqtool_json.h for cv190x"
        fi
        popd
    else
        pushd ${ISP_EXECSH_DIR}
        source generate_toolJson.sh ${CVI_CHIP_ARCH}
        popd
        pushd ${ISP_BIN_EXECSH_DIR}
        source CalPqBinMD5.sh
        popd

        cp -f ${ISP_PQTOOLJSON_FILE} ${ISP_DAEMON_DIR}
        cd ${ISP_DAEMON_DIR}
        xxd -i ${OUTPUT} > cvi_pqtool_json.h

        if [ -f ${OUTPUT} ]
        then
            rm ${OUTPUT}
        fi
        cd - > /dev/null
    fi
fi
