QT += quick quickcontrols2 network dbus
CONFIG += c++17
TARGET = omarchy-pet-studio
SOURCES += src/main.cpp src/pet.cpp src/filepicker.cpp src/agents.cpp src/activity.cpp \
           src/hyprland.cpp src/hyprlandwatcher.cpp src/notifier.cpp src/hooks.cpp src/bridge.cpp
HEADERS += src/pet.h src/filepicker.h src/agents.h src/activity.h \
           src/hyprland.h src/hyprlandwatcher.h src/notifier.h src/hooks.h src/bridge.h
RESOURCES += src/resources.qrc
LIBS += -larchive -lLayerShellQtInterface
