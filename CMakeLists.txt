cmake_minimum_required(VERSION 3.21)

project(VisionMasterPersonal VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Multimedia OpenGLWidgets Network)
find_package(Python3 3.13 REQUIRED COMPONENTS Interpreter Development.Embed)
get_filename_component(Python3_RUNTIME_ROOT "${Python3_EXECUTABLE}" DIRECTORY)
file(TO_CMAKE_PATH "${Python3_EXECUTABLE}" Python3_EXECUTABLE_CMAKE_PATH)

set(_yolo_python_default "${Python3_EXECUTABLE}")
if(WIN32 AND EXISTS "${Python3_RUNTIME_ROOT}/envs/yolov8n/python.exe")
    set(_yolo_python_default "${Python3_RUNTIME_ROOT}/envs/yolov8n/python.exe")
endif()
set(YOLO_PYTHON_EXECUTABLE "${_yolo_python_default}" CACHE FILEPATH "Python interpreter with ultralytics installed")
file(TO_CMAKE_PATH "${YOLO_PYTHON_EXECUTABLE}" YOLO_PYTHON_EXECUTABLE_CMAKE_PATH)

if(WIN32)
    find_program(QT_DEPLOY_TOOL
        NAMES windeployqt windeployqt6
        HINTS "${Qt6_DIR}/../../../bin"
        REQUIRED
    )
endif()

add_subdirectory(third_party/nodeeditor)

add_executable(VisionMasterPersonal
    src/main.cpp
    src/ui/DisplayAnimationDriver.h
    src/ui/SpringMotion.h
    src/ui/ProGraphitePainters.h
    src/ui/StudioChrome.h
    src/ui/CanvasQuickAdd.h
    src/ui/PreviewAnalytics.h
    src/ui/RuntimeTelemetry.h
    src/ui/AiDebugServer.h
    src/shared/CvNodeBase.h
    src/media/CameraImageAdjustments.cpp
    src/media/CameraImageAdjustments.h
    src/media/MediaNodes.cpp
    src/media/MediaNodes.h
    src/features/GeometryLocatorNode.cpp
    src/features/GeometryLocatorNode.h
    src/color/GrayscaleNode.cpp
    src/color/GrayscaleNode.h
    src/segmentation/ThresholdNode.cpp
    src/segmentation/ThresholdNode.h
    src/filtering/GaussianBlurNode.cpp
    src/filtering/GaussianBlurNode.h
    src/filtering/MedianBlurNode.cpp
    src/filtering/MedianBlurNode.h
    src/filtering/BilateralFilterNode.cpp
    src/filtering/BilateralFilterNode.h
    src/morphology/ErodeNode.cpp
    src/morphology/ErodeNode.h
    src/morphology/DilateNode.cpp
    src/morphology/DilateNode.h
    src/morphology/MorphologyExNode.cpp
    src/morphology/MorphologyExNode.h
    src/transforms/ImageFlipNode.cpp
    src/transforms/ImageFlipNode.h
    src/transforms/ImageRotateNode.cpp
    src/transforms/ImageRotateNode.h
    src/transforms/ImageResizeNode.cpp
    src/transforms/ImageResizeNode.h
    src/transforms/CopyMakeBorderNode.cpp
    src/transforms/CopyMakeBorderNode.h
    src/transforms/RoiCropNode.cpp
    src/transforms/RoiCropNode.h
    src/segmentation/BitwiseAndNode.cpp
    src/segmentation/BitwiseAndNode.h
    src/segmentation/bitwise_or/BitwiseOrNode.cpp
    src/segmentation/bitwise_or/BitwiseOrNode.h
    src/color/cvt_color/CvtColorNode.cpp
    src/color/cvt_color/CvtColorNode.h
    src/segmentation/in_range/InRangeNode.cpp
    src/segmentation/in_range/InRangeNode.h
    src/color/merge/MergeNode.cpp
    src/color/merge/MergeNode.h
    src/color/equalize_hist/EqualizeHistNode.cpp
    src/color/equalize_hist/EqualizeHistNode.h
    src/drawing/rectangle/RectangleNode.cpp
    src/drawing/rectangle/RectangleNode.h
    src/color/clahe/CLAHENode.cpp
    src/color/clahe/CLAHENode.h
    src/drawing/draw_contours/DrawContoursNode.cpp
    src/drawing/draw_contours/DrawContoursNode.h
    src/drawing/polylines/PolylinesNode.h
    src/calibration/undistort/UndistortNode.cpp
    src/calibration/undistort/UndistortNode.h
    src/calibration/get_optimal_new_camera_matrix/GetOptimalNewCameraMatrixNode.cpp
    src/calibration/get_optimal_new_camera_matrix/GetOptimalNewCameraMatrixNode.h
    src/calibration/undistort_points/UndistortPointsNode.cpp
    src/calibration/undistort_points/UndistortPointsNode.h
    src/color/normalize/NormalizeNode.cpp
    src/color/normalize/NormalizeNode.h
    src/contours/contour_area/ContourAreaNode.cpp
    src/contours/contour_area/ContourAreaNode.h
    src/contours/arc_length/ArcLengthNode.cpp
    src/contours/arc_length/ArcLengthNode.h
    src/measurement/min_max_loc/MinMaxLocNode.cpp
    src/measurement/min_max_loc/MinMaxLocNode.h
    src/contours/point_polygon_test/PointPolygonTestNode.cpp
    src/contours/point_polygon_test/PointPolygonTestNode.h
    src/contours/min_area_rect/MinAreaRectNode.cpp
    src/contours/min_area_rect/MinAreaRectNode.h
    src/features/good_features_to_track/GoodFeaturesToTrackNode.cpp
    src/features/good_features_to_track/GoodFeaturesToTrackNode.h
    src/contours/box_points/BoxPointsNode.cpp
    src/contours/box_points/BoxPointsNode.h
    src/contours/bounding_rect/BoundingRectNode.cpp
    src/contours/bounding_rect/BoundingRectNode.h
    src/color/split/SplitNode.cpp
    src/color/split/SplitNode.h
    src/segmentation/flood_fill/FloodFillNode.cpp
    src/segmentation/flood_fill/FloodFillNode.h
    src/features/hough_lines_p/HoughLinesPNode.cpp
    src/features/hough_lines_p/HoughLinesPNode.h
    src/features/float_response/FloatResponseNode.cpp
    src/features/float_response/FloatResponseNode.h
    src/recognition/dnn_tools/DnnToolsNode.cpp
    src/recognition/dnn_tools/DnnToolsNode.h
    src/color/histogram_tracking/HistogramTrackingNode.cpp
    src/color/histogram_tracking/HistogramTrackingNode.h
    src/motion/motion_tools/MotionToolsNode.cpp
    src/motion/motion_tools/MotionToolsNode.h
    src/recognition/yolo_tools/YoloNode.cpp
    src/recognition/yolo_tools/YoloNode.h
    src/calibration/pose_tools/PoseToolsNode.cpp
    src/calibration/pose_tools/PoseToolsNode.h
    src/segmentation/segmentation_tools/SegmentationToolsNode.cpp
    src/segmentation/segmentation_tools/SegmentationToolsNode.h
    src/recognition/qr_decode/QrDecodeNode.cpp
    src/recognition/qr_decode/QrDecodeNode.h
    src/filtering/MeanBlurNode.cpp
    src/filtering/MeanBlurNode.h
    src/features/CannyNode.cpp
    src/features/CannyNode.h
    src/contours/CvContoursNode.cpp
    src/contours/CvContoursNode.h
    src/PythonProcessEnvironment.cpp
    src/PythonProcessEnvironment.h
    src/measurement/MeasurementNode.cpp
    src/measurement/MeasurementNode.h
    src/recognition/OcrNode.cpp
    src/recognition/OcrNode.h
    src/scripting/LogicNode.cpp
    src/scripting/LogicNode.h
    src/calibration/CameraCalibrationNode.cpp
    src/calibration/CameraCalibrationNode.h
)

target_link_libraries(VisionMasterPersonal PRIVATE
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::OpenGLWidgets
    Qt6::Network
    QtNodes::QtNodes
    Python3::Python
)

target_include_directories(VisionMasterPersonal PRIVATE src)

qt_add_resources(VisionMasterPersonal "navigation_icons"
    PREFIX "/navigation"
    BASE "src/ui/icons"
    FILES
        src/ui/icons/arrow-left.svg
        src/ui/icons/check.svg
        src/ui/icons/chevron-left.svg
        src/ui/icons/chevron-right.svg
        src/ui/icons/x.svg
        src/ui/icons/LICENSE.txt
)
qt_add_resources(VisionMasterPersonal "workspace_art"
    PREFIX "/workspace"
    BASE "src/ui/art"
    FILES src/ui/art/workspace.svg
)
qt_add_resources(VisionMasterPersonal "application_icon"
    PREFIX "/branding"
    BASE "src/ui/icons"
    FILES
        src/ui/icons/VisionMaster-Personal.ico
        src/ui/icons/VisionMaster-Personal.png
)
if(WIN32)
    enable_language(RC)
    target_sources(VisionMasterPersonal PRIVATE src/ui/icons/VisionMaster-Personal.rc)
    target_include_directories(VisionMasterPersonal PRIVATE src/ui/icons)
endif()
target_compile_definitions(VisionMasterPersonal PRIVATE
    OCR_PYTHON_EXECUTABLE=\"${Python3_EXECUTABLE_CMAKE_PATH}\"
    YOLO_PYTHON_EXECUTABLE=\"${YOLO_PYTHON_EXECUTABLE_CMAKE_PATH}\"
)

if(MSVC)
    target_compile_options(VisionMasterPersonal PRIVATE /utf-8)
endif()

set(VISIONMASTER_PYTHON_SCRIPTS
    calibration/camera_calibration.py
    calibration/get_optimal_new_camera_matrix/get_optimal_new_camera_matrix.py
    calibration/pose_tools/pose_tools.py
    calibration/undistort_points/undistort_points.py
    calibration/undistort/undistort.py
    color/clahe/clahe.py
    color/cvt_color/cvt_color.py
    color/equalize_hist/equalize_hist.py
    color/grayscale.py
    color/histogram_tracking/histogram_tracking.py
    color/merge/merge.py
    color/normalize/normalize.py
    color/split/split.py
    contours/arc_length/arc_length.py
    contours/bounding_rect/bounding_rect.py
    contours/box_points/box_points.py
    contours/contour_area/contour_area.py
    contours/cv_contours.py
    contours/min_area_rect/min_area_rect.py
    contours/point_polygon_test/point_polygon_test.py
    drawing/draw_contours/draw_contours.py
    drawing/polylines/polylines.py
    drawing/rectangle/rectangle.py
    features/float_response/float_response.py
    features/geometry_locator.py
    features/good_features_to_track/good_features_to_track.py
    features/hough_lines_p/hough_lines_p.py
    measurement/geometry_measurement.py
    measurement/min_max_loc/min_max_loc.py
    motion/motion_tools/motion_tools.py
    recognition/dnn_tools/dnn_tools.py
    recognition/ocr.py
    recognition/qr_decode/qr_decode.py
    recognition/yolo_tools/yolo_tools.py
    scripting/logic.py
    segmentation/bitwise_or/bitwise_or.py
    segmentation/cv_threshold.py
    segmentation/flood_fill/flood_fill.py
    segmentation/in_range/in_range.py
    segmentation/segmentation_tools/segmentation_tools.py
    shared/cv_image_ops.py
    shared/python_worker_daemon.py
)
foreach(script IN LISTS VISIONMASTER_PYTHON_SCRIPTS)
    get_filename_component(script_dir "${script}" DIRECTORY)
    add_custom_command(TARGET VisionMasterPersonal POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:VisionMasterPersonal>/${script_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/src/${script}"
            "$<TARGET_FILE_DIR:VisionMasterPersonal>/${script}"
        VERBATIM
    )
endforeach()

add_custom_command(TARGET VisionMasterPersonal POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${Python3_RUNTIME_ROOT}/python313.dll"
        "$<TARGET_FILE_DIR:VisionMasterPersonal>/python313.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${Python3_RUNTIME_ROOT}/python3.dll"
        "$<TARGET_FILE_DIR:VisionMasterPersonal>/python3.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${Python3_RUNTIME_ROOT}/zlib.dll"
        "$<TARGET_FILE_DIR:VisionMasterPersonal>/zlib.dll"
    COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/src/package_python_runtime.py"
        --stdlib "${Python3_STDLIB}"
        --dlls "${Python3_RUNTIME_ROOT}/DLLs"
        --output "$<TARGET_FILE_DIR:VisionMasterPersonal>/python_runtime"
    COMMAND ${CMAKE_COMMAND} -E rm -rf
        "$<TARGET_FILE_DIR:VisionMasterPersonal>/python_packages"
    COMMAND "${Python3_EXECUTABLE}" -B -m pip install
        --disable-pip-version-check
        --progress-bar off
        --ignore-installed
        --no-warn-conflicts
        --no-compile
        --upgrade
        --target "$<TARGET_FILE_DIR:VisionMasterPersonal>/python_packages"
        -r "${CMAKE_CURRENT_SOURCE_DIR}/requirements.txt"
)

if(WIN32)
    add_custom_command(TARGET VisionMasterPersonal POST_BUILD
        COMMAND "${QT_DEPLOY_TOOL}"
            "$<$<CONFIG:Debug>:--debug>"
            "$<$<NOT:$<CONFIG:Debug>>:--release>"
            --no-translations
            "$<TARGET_FILE:VisionMasterPersonal>"
    )
endif()
