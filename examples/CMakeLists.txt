add_executable(widgetinspect_demo
    main.cpp
)

set_target_properties(widgetinspect_demo PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

target_link_libraries(widgetinspect_demo
    PRIVATE
        widgetinspect
        Qt${QT_VERSION_MAJOR}::Widgets
)

widgetinspect_enable_runtime_deploy(widgetinspect_demo)
