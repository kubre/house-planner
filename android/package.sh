set -eu
sdk=${ANDROID_HOME:-$HOME/Android/Sdk}
build_tools="$sdk/build-tools/35.0.0"
export JAVA_HOME=${JAVA_HOME:-$HOME/.local/opt/jdk21}
export PATH="$JAVA_HOME/bin:$build_tools:$PATH"
root=$PWD
output=$root/build/android
resources="$output/launcher"
mkdir -p "$resources/drawable-xxxhdpi" "$resources/mipmap-nodpi"
cp -R android/res/. "$resources/"
build/application-icon "$resources/mipmap-nodpi/house_planner.png"
for layer in background foreground monochrome; do
    build/application-icon "$resources/drawable-xxxhdpi/house_$layer.png" "$layer"
done
aapt2 compile --dir "$resources" -o "$output/resources.zip"
aapt2 link -I "$sdk/platforms/android-35/android.jar" --manifest android/AndroidManifest.xml -o "$output/package.apk" "$output/resources.zip"
mkdir -p "$output/classes"
javac --release 11 -cp "$sdk/platforms/android-35/android.jar" -d "$output/classes" android/PlannerActivity.java
d8 --lib "$sdk/platforms/android-35/android.jar" --min-api 26 --output "$output" "$output/classes/in/kubre/houseplanner/PlannerActivity.class"
cd "$output"
zip -q -0 package.apk classes.dex lib/*/libhouse_planner.so
zipalign -P 16 -f 4 package.apk aligned.apk
if [ ! -e development.keystore ]; then
    keytool -genkeypair -keystore development.keystore -storepass android -alias androiddebugkey -keypass android \
        -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=House Planner Local Build"
fi
apksigner sign --ks development.keystore --ks-pass pass:android --key-pass pass:android --out HousePlanner.apk aligned.apk
apksigner verify --verbose HousePlanner.apk
zipalign -c -P 16 4 HousePlanner.apk
