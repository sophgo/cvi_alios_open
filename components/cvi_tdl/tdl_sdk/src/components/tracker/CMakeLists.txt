project(tracker)

include_directories(
                    ${REPO_DIR}/include
                    ${REPO_DIR}/include/framework
                    ${REPO_DIR}/include/components
                    ${REPO_DIR}/include/nn
                    ${CMAKE_CURRENT_SOURCE_DIR}/
                    )

file(GLOB_RECURSE SRC_FRAMWORK_FILES_CUR ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)

# Single object tracking (sot/) needs grabCut / colour segmentation from
# OpenCV for point-initialised targets; only built when OpenCV is configured.
if(NOT HAVE_OPENCV)
  list(FILTER SRC_FRAMWORK_FILES_CUR EXCLUDE REGEX "/sot/")
endif()

message(STATUS "SRC_MOT_FILES_CUR: ${SRC_FRAMWORK_FILES_CUR}")
add_library(${PROJECT_NAME} OBJECT ${SRC_FRAMWORK_FILES_CUR})
