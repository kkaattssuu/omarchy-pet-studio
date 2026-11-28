QT += quick quickcontrols2 network dbus
CONFIG += c++17
TARGET = omarchy-pet-studio
SOURCES += src/main.cpp src/pet.cpp src/filepicker.cpp src/agents.cpp
HEADERS += src/pet.h src/filepicker.h src/agents.h
RESOURCES += src/resources.qrc
LIBS += -larchive -lLayerShellQtInterface
