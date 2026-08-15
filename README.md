# obs-text-slideshow

[![latest-tag](https://badgen.net/github/release/jbwong05/obs-text-slideshow)](https://github.com/jbwong05/obs-text-slideshow)
[![Downloads](https://img.shields.io/github/downloads/jbwong05/obs-text-slideshow/total?cacheSeconds=3600)](https://github.com/jbwong05/obs-text-slideshow/releases)
![CI Multiplatform Build](https://github.com/jbwong05/obs-text-slideshow/actions/workflows/main.yml/badge.svg)
[![Donate](https://img.shields.io/badge/Donate-PayPal-green.svg)](https://www.paypal.com/donate/?business=924NBJPZRVNXY&no_recurring=0&currency_code=USD)

Inspired by the built in [image slideshow](https://github.com/obsproject/obs-studio/blob/master/plugins/image-source/obs-slideshow.c), except for text sources instead. Both Free Type 2 and GDI+ are supported. Useful for displaying song lyrics, captions, etc.

## Usage
This plugin functions exactly as the built in [image slideshow](https://github.com/obsproject/obs-studio/blob/master/plugins/image-source/obs-slideshow.c) plugin, except instead of transitioning between image sources it transitions between text sources instead. Simply click the add source button and add the Text Slide Show source. Text sources can be added manually using the default `Slide Texts` box or read from file by selecting the read from file option and specifying the file path(s). The expected format of the text file(s) is described [below](https://github.com/jbwong05/obs-text-slideshow#text-file-format). Transitioning between text sources manually can be done using OBS's media controls or using the built in [dock](https://github.com/jbwong05/obs-text-slideshow#dock).

### Text file format
#### Single text file format
By default, if no custom delimiter is specified, the new line character is chosen as the delimiter as follows:
```
text for first
text source

text for second text source

text for third text
source

single line is supported

multiline is
supported

etc.
```
Custom delimiters can also be specified so other characters can be used as delimiters instead of the new line character.

#### Multiple text file format
For the multiple text file option, the text from each text file corresponds to the text for one text source in the slideshow.

### Dock
To open the dock, Select View -> Docks -> OBS Text Slide Show. The dock will display the first Text Slide Show source for the current scene as well as all of its text sources below. Clicking on the text sources on the dock will cause the source to transition to this text source. The drop down at the top of the dock can be used to have the dock display another Text Slide Show on the current scene other than the first. Only Text Slide Show sources on the current scene can be viewed on the dock. When the current scene is changed, the dock and will update accordingly to include only the Text Slide Show sources on the new scene.

## Installation
Installers can be found in the [Releases](https://github.com/jbwong05/obs-text-slideshow/releases) section.

Note: The Windows and macOS installers are currently unsigned because I don't have money to purchase a certificate to sign the Windows installer or to purchase a subscription for the Apple Developer program in order to sign and notarize the macOS pkg installer. Unfortunately as a result these installers may be flagged by certain antivirus programs and may have to be temporarily disabled in order for the installer to be allowed to run.

## Building from Source

The supported build uses CMake presets and Qt 6. It targets OBS Studio 32.2.1 or later.

### Ubuntu 24.04

Install the build dependencies from the official OBS PPA, then configure and build without elevated privileges:

```
sudo add-apt-repository ppa:obsproject/obs-studio
sudo apt update
sudo apt install cmake ninja-build pkg-config libobs-dev libsimde-dev qt6-base-dev

cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64 --parallel
ctest --preset ubuntu-x86_64
```

The staged plugin and locale files are written beneath `build_x86_64/rundir/RelWithDebInfo`.

### Windows 11 x64

Install Visual Studio 2022 with the Desktop development with C++ workload, Windows 11 SDK 10.0.26100.0, Git, and CMake 3.28 or newer. The configure preset downloads the pinned OBS 32.2.1 SDK sources and matching OBS/Qt dependencies into the ignored `.deps` directory.

```
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel
ctest --preset windows-x64
```

The staged plugin and locale files are written beneath `build_x64/rundir/RelWithDebInfo`.

## Possible future work
- [x] Text input from files (UTF-8)
- [ ] Individual text settings for each text source
- [x] GUI dock for easier transitioning between sources
  - [x] Find work around for the need for a `refresh sources` button; ~~because the obs-frontend-api doesn't have a source added or edited event~~ libobs handles the different signals for sources and not the frontend api
