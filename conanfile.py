from conan import ConanFile
from conan.tools.cmake import cmake_layout

class MyProjectConan(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeToolchain", "CMakeDeps"

    def requirements(self):
        self.requires("boost/1.91.0")  
        self.requires("magic_enum/0.9.8")
        self.requires("mp-units/2.5.0")     
        self.requires("live555/1.27.0")
        self.requires("highs/1.16.1")        
    def layout(self):
        cmake_layout(self)