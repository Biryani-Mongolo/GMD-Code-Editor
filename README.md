# GMD Code Editor (Geode)

Prepared project for Geometry Dash 2.2081. The source files are placed in `src/`, matching `CMakeLists.txt`.

## Build

This project requires the Geode SDK and cannot be compiled by simply copying the source files into the Geode mods folder.

The GitHub Actions workflow at `.github/workflows/build.yml` builds Windows, macOS, iOS, Android 32-bit and Android 64-bit binaries. To run it, upload this folder as a GitHub repository, open **Actions**, select **Build Binaries**, and choose **Run workflow**. Download the resulting **Build Output** artifact and install the `.geode` file matching your platform.
