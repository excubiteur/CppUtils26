from conan import ConanFile
from conan.tools.cmake import CMakeToolchain, cmake_layout

class MyProjectConan(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps"

    def requirements(self):
        self.requires("boost/1.91.0")  
        self.requires("magic_enum/0.9.8")
        self.requires("mp-units/2.5.0")     
        self.requires("live555/1.27.0")
        self.requires("highs/1.16.1")
        self.requires("ffmpeg/9.1")        

    def layout(self):
        cmake_layout(self)

    def generate(self):
        # C++ modules need Ninja; CMake's Makefile generators can't build them.
        CMakeToolchain(self, generator="Ninja").generate()
