#!/bin/bash
# 构建静态的 librime
# 使用系统安装的依赖，只编译 librime 为静态库

# 获取脚本所在目录的绝对路径（项目目录）
PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
echo "项目目录: $PROJECT_DIR"

# vrime 目录在项目目录的上一级
RIME_DIR="$(dirname "$PROJECT_DIR")/vrime"
echo "Rime 源码目录: $RIME_DIR"

BUILD_DIR="$PROJECT_DIR/build/rime_static"
INSTALL_DIR="$BUILD_DIR/install"
BOOST_DIR="$BUILD_DIR/boost"
BOOST_VERSION="1.83.0"
BOOST_INSTALL="$BOOST_DIR/install"

# 检查系统依赖
echo "========================================="
echo "检查系统依赖"
echo "========================================="
MISSING_DEPS=""

# 检查开发包
for pkg in yaml-cpp leveldb marisa opencc; do
    pkg_found=0
    for file in /usr/include/${pkg} /usr/include/$pkg /usr/lib/*$pkg*; do
        [ -e "$file" ] && pkg_found=1 && break
    done
    if [ $pkg_found -eq 1 ]; then
        echo "✓ $pkg: 已安装"
    else
        MISSING_DEPS="$MISSING_DEPS $pkg"
        echo "✗ $pkg: 未找到"
    fi
done

# 检查 boost
for lib in boost_system boost_filesystem boost_regex boost_program_options; do
    lib_found=0
    for file in /usr/lib/*$lib* /usr/lib/x86_64-linux-gnu/*$lib*; do
        [ -e "$file" ] && lib_found=1 && break
    done
    if [ $lib_found -eq 1 ]; then
        echo "✓ boost::$lib: 已安装"
    else
        MISSING_DEPS="$MISSING_DEPS boost::$lib"
        echo "✗ boost::$lib: 未找到"
    fi
done

if [ -n "$MISSING_DEPS" ]; then
    echo ""
    echo "错误: 缺少以下依赖：$MISSING_DEPS"
    echo "请先安装："
    echo "  sudo apt-get install -y libyaml-cpp-dev libleveldb-dev libmarisa-dev libopencc-dev libgoogle-glog-dev"
    exit 1
fi

echo ""
echo "========================================="
echo "构建 Boost $BOOST_VERSION（静态）"
echo "========================================="

mkdir -p "$BOOST_DIR"
cd "$BOOST_DIR"

if [ ! -d "boost_${BOOST_VERSION//./_}" ]; then
    echo "下载 Boost $BOOST_VERSION..."
    wget -q "https://sourceforge.net/projects/boost/files/boost/${BOOST_VERSION}/boost_${BOOST_VERSION//./_}.tar.bz2/download" -O boost_${BOOST_VERSION//./_}.tar.bz2
    tar xjf boost_${BOOST_VERSION//./_}.tar.bz2
fi

cd "boost_${BOOST_VERSION//./_}"
if [ ! -f "$BOOST_INSTALL/lib/libboost_system.a" ]; then
    echo "编译 Boost（仅需要的库）..."
    ./bootstrap.sh --prefix="$BOOST_INSTALL" --with-libraries=system,filesystem,regex,program_options
    ./b2 install link=static runtime-link=static threading=multi cxxflags="-fPIC"
fi

echo "Boost 编译完成"
echo ""

# 创建构建目录
mkdir -p "$BUILD_DIR"
mkdir -p "$INSTALL_DIR"

# 构建 librime（静态链接）
echo ""
echo ">>> 构建 librime（静态）..."

# 切换到项目目录
cd "$PROJECT_DIR" || exit 1

# Rime 源码目录
RIME_SOURCE_DIR="$RIME_DIR/librime"

# 清理之前的构建
# rm -rf "$BUILD_DIR/librime"
# mkdir -p "$BUILD_DIR/librime"

cmake -S "$RIME_SOURCE_DIR" -B "$BUILD_DIR/librime" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=OFF \
    -DBUILD_STATIC=ON \
    -DBUILD_TEST=OFF \
    -DENABLE_TIMESTAMP=OFF \
    -DENABLE_LOGGING=ON \
    -DBUILD_WITH_MERGED_PLUGINS=OFF \
    -DCMAKE_INSTALL_PREFIX="$INSTALL_DIR" \
    -DBOOST_ROOT="$BOOST_INSTALL" \
    -DBoost_DIR="$BOOST_INSTALL" \
    -DCMAKE_PREFIX_PATH="$BOOST_INSTALL"

cmake --build "$BUILD_DIR/librime"
cmake --install "$BUILD_DIR/librime"

echo ""
echo "========================================="
echo "静态 librime 构建完成！"
echo "========================================="
echo ""
echo "安装目录: $INSTALL_DIR"
echo ""
echo "静态库文件:"
ls -lh "$INSTALL_DIR/lib/"*.a 2>/dev/null || echo "  无"
echo ""
echo "头文件目录:"
ls "$INSTALL_DIR/include/" 2>/dev/null | head -15 || echo "  无"
echo ""
echo "链接库时需要的参数:"
echo "  -I$INSTALL_DIR/include"
echo "  -I$BOOST_INSTALL/include"
echo "  -L$INSTALL_DIR/lib"
echo "  -L$BOOST_INSTALL/lib"
echo "  -lyaml-cpp -lleveldb -lmarisa -lopencc -lglog -lgflags -lrime"
echo "  -lboost_system -lboost_filesystem -lboost_regex -lboost_program_options"
