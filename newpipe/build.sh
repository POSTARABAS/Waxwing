#!/bin/sh
# Rebuilds newpipe-bridge.jar. Run with: sh build.sh <dir containing the unpacked sources and jars>
set -e
here=$(cd "$(dirname "$0")" && pwd); cd "$1"
rm -rf out gen && mkdir -p out gen
src=NewPipeExtractor-0.26.5
# same meaning, spelled the way the older Rhino in most distros understands it
sed -i "s/setInterpretedMode(true)/setOptimizationLevel(-1)/" $src/extractor/src/main/java/org/schabi/newpipe/extractor/utils/JavaScript.java
J=/usr/share/java
cp="$J/protobuf.jar:$J/rhino.jar:$J/jsr305.jar:$J/jsoup.jar"
protoc --java_out=gen -I $src/extractor/src/main/proto $(find $src -name '*.proto')
find gen $src/extractor/src/main/java $src/timeago-parser/src/main/java \
     nanojson-master/src/main/java -name '*.java' ! -name module-info.java > sources.txt
javac -nowarn --release 11 -encoding utf-8 -d out -cp "$cp" @sources.txt "$here/Bridge.java"
for j in protobuf rhino jsoup; do (cd out && jar xf $J/$j.jar); done
cp -r $src/extractor/src/main/resources/. out/ 2>/dev/null || true
rm -rf out/META-INF/*.SF out/META-INF/*.RSA out/META-INF/MANIFEST.MF out/module-info.class
jar --create --file "$here/newpipe-bridge.jar" --main-class Bridge -C out .
