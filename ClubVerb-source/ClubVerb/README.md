# Club Verb (VST3)

A reverb that models a live club (tight early reflections + a short, damped,
slightly modulated 8-line feedback tail), followed by an EQ:
low cut, low shelf (250 Hz), parametric mid, high shelf (6 kHz), high cut.
By default the EQ only affects the reverb signal; "EQ the dry signal too" puts it on the whole output.

## Build on macOS (no Xcode project needed)
    brew install cmake ninja
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
    cmake --build build
    codesign --force --deep -s - "build/ClubVerb_artefacts/Release/VST3/Club Verb.vst3"
    cp -R "build/ClubVerb_artefacts/Release/VST3/Club Verb.vst3" ~/Library/Audio/Plug-Ins/VST3/

(needs Xcode command-line tools: `xcode-select --install`). JUCE is downloaded automatically.

## Or build without a Mac
Push this folder to a GitHub repo -> Actions -> "Build Club Verb (macOS VST3)" -> Run workflow,
then download the artifact zip.

## If macOS says the plugin is damaged / can't be opened
    xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Club Verb.vst3"
