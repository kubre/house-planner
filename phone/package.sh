set -eu
output=${1:?usage: phone/package.sh OUTPUT_FOLDER [KEYSTORE]}
mkdir -p "$output"
output=$(cd "$output" && pwd)
keystore=${2:-$output/development.keystore}
sdk=${ANDROID_HOME:-$HOME/Android/Sdk}
export JAVA_HOME=${JAVA_HOME:-$HOME/.local/opt/jdk21}
export PATH="$JAVA_HOME/bin:$sdk/build-tools/35.0.0:$PATH"
platform="$sdk/platforms/android-35/android.jar"
cd "$(dirname "$0")/.."
rm -rf "$output/launcher" "$output/classes" "$output/lib"
mkdir -p "$output/launcher/drawable-xxxhdpi" "$output/launcher/mipmap-nodpi" "$output/classes" "$output/lib/arm64-v8a"
cp -R phone/res/. "$output/launcher/"
blood build icons.main -o "$output/icons"
"$output/icons" whole "$output/launcher/mipmap-nodpi/house_planner.png"
for layer in background foreground monochrome; do "$output/icons" "$layer" "$output/launcher/drawable-xxxhdpi/house_$layer.png"; done
blood build phone --target android-arm64 --emit cdylib -o "$output/lib/arm64-v8a/libhouse_planner.so"
aapt2 compile --dir "$output/launcher" -o "$output/resources.zip"
aapt2 link -I "$platform" --manifest phone/AndroidManifest.xml -o "$output/package.apk" "$output/resources.zip"
javac --release 11 -cp "$platform" -d "$output/classes" window/android/WindowActivity.java
d8 --lib "$platform" --min-api 28 --output "$output" "$output/classes/window/WindowActivity.class"
cd "$output"
zip -q -9 package.apk classes.dex lib/arm64-v8a/libhouse_planner.so
zipalign -P 16 -f 4 package.apk aligned.apk
if [ ! -e "$keystore" ]; then
    keytool -genkeypair -keystore "$keystore" -storepass android -alias androiddebugkey -keypass android \
        -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=House Planner Local Build"
fi
apksigner sign --ks "$keystore" --ks-pass pass:android --key-pass pass:android --out HousePlanner.apk aligned.apk
apksigner verify --verbose HousePlanner.apk
zipalign -c -P 16 4 HousePlanner.apk
