#include "flzip_user_root_snapshot_lexical_fixture.hpp"

#include <span>
#include <utility>

namespace flitzzip::clean_user_root_snapshot::fixture {
namespace {
constexpr std::array<std::string_view, 258U> paths{{
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "Archive.flitz/a.txt",
    "FLITZ-STAGE-01",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "f0.bin",
    "f1.bin",
    "f2.bin",
    "f3.bin",
    "f4.bin",
    "f5.bin",
    "f6.bin",
    "f7.bin",
    "f8.bin",
    "f9.bin",
    "f10.bin",
    "f11.bin",
    "f12.bin",
    "f13.bin",
    "f14.bin",
    "f15.bin",
    "f16.bin",
    "f17.bin",
    "f18.bin",
    "f19.bin",
    "f20.bin",
    "f21.bin",
    "f22.bin",
    "f23.bin",
    "f24.bin",
    "f25.bin",
    "f26.bin",
    "f27.bin",
    "f28.bin",
    "f29.bin",
    "f30.bin",
    "f31.bin",
    "f32.bin",
    "f33.bin",
    "f34.bin",
    "f35.bin",
    "f36.bin",
    "f37.bin",
    "f38.bin",
    "f39.bin",
    "f40.bin",
    "f41.bin",
    "f42.bin",
    "f43.bin",
    "f44.bin",
    "f45.bin",
    "f46.bin",
    "f47.bin",
    "f48.bin",
    "f49.bin",
    "f50.bin",
    "f51.bin",
    "f52.bin",
    "f53.bin",
    "f54.bin",
    "f55.bin",
    "f56.bin",
    "f57.bin",
    "f58.bin",
    "f59.bin",
    "f60.bin",
    "f61.bin",
    "f62.bin",
    "f63.bin",
    "f64.bin",
    "",
    "sub\\one",
    "C:/root/one",
    "a/../one",
    ".hidden",
    "with space",
    "a/x",
    "A/y",
    "a/x",
    "a/X",
    "a",
    "a/x",
    "a/x",
    "a",
    "a",
    "a",
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbb"
    "bbbbbbbbbbbbbbb",
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbb"
    "bbbbbbbbbbbbbbbb",
    "a/a/a/a/a/a/a/a/a",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "f00aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f01aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f02aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f03aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f04aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f05aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f06aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f07aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f08aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f09aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f10aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f11aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f12aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f13aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f14aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f15aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f16aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f17aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f18aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f19aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f20aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f21aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f22aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f23aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f24aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f25aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f26aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f27aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f28aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f29aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f30aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f31aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f32aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f33aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f34aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f35aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f36aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f37aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f38aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f39aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f40aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f41aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f42aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f43aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f44aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f45aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f46aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f47aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f48aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f49aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f50aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f51aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f52aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f53aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f54aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f55aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f56aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f57aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f58aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f59aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f60aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f61aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f62aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "f63aaaaaaaaaaaaaaaaaaaaaaaaaaa/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbb"
    "bbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbb"
    "bbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb/cccccccc"
    "ccccccccccccccc",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
    "one.txt",
    "sub/two.bin",
    "sub/deep/three.dat",
}};
struct Row {
    std::string_view id, source, destination, final_leaf, staging_leaf;
    std::size_t start, count;
    PlanStatus want;
    std::size_t absolute, directories, members, owners;
};
constexpr std::array<Row, 55U> rows{{
    {"siblings", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 0U, 3U,
     PlanStatus::ok, 5U, 2U, 3U, 10U},
    {"same_root", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Work", "archive.flitz", "flitz-stage-01", 3U, 3U,
     PlanStatus::ok, 4U, 2U, 3U, 9U},
    {"same_root_final_alias", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Work", "archive.flitz", "flitz-stage-01", 6U,
     1U, PlanStatus::destination_alias, 0U, 0U, 0U, 0U},
    {"same_root_stage_alias", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Work", "archive.flitz", "flitz-stage-01", 7U,
     1U, PlanStatus::destination_alias, 0U, 0U, 0U, 0U},
    {"nested_dest", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Work\\Child", "archive.flitz", "flitz-stage-01", 8U,
     3U, PlanStatus::nested_root, 0U, 0U, 0U, 0U},
    {"nested_source", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice", "archive.flitz", "flitz-stage-01", 11U, 3U,
     PlanStatus::nested_root, 0U, 0U, 0U, 0U},
    {"root_alias_shared", "C:\\Users\\Alice\\Work", "C:\\users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 14U,
     3U, PlanStatus::root_alias, 0U, 0U, 0U, 0U},
    {"root_alias_whole", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\work", "archive.flitz", "flitz-stage-01", 17U, 3U,
     PlanStatus::root_alias, 0U, 0U, 0U, 0U},
    {"other_drive", "C:\\Users\\Alice\\Work", "D:\\Out", "archive.flitz", "flitz-stage-01", 20U, 3U, PlanStatus::volume,
     0U, 0U, 0U, 0U},
    {"root_drive_only", "C:\\", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 23U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"lower_drive", "c:\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 26U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"relative_root", "Work\\Sub", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 29U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"device_prefix", "\\\\?\\C:\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 32U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"unc", "\\\\Server\\Share\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 35U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"slash", "C:/Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 38U, 3U, PlanStatus::absolute,
     0U, 0U, 0U, 0U},
    {"trailing_separator", "C:\\Work\\", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 41U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"duplicate_separator", "C:\\Work\\\\Sub", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 44U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"dot", "C:\\Work\\.\\Sub", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 47U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"dotdot", "C:\\Work\\..\\Sub", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 50U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"ads", "C:\\Work:stream", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 53U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"reserved", "C:\\CON.txt", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 56U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"trailing_space", "C:\\Work ", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 59U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"trailing_dot", "C:\\Work.", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 62U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"tilde_alias", "C:\\WORK~1", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 65U, 3U,
     PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"unicode_explicit_gap", "C:\\Greek-\316\221", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 68U,
     3U, PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"ordinary_space_root", "C:\\Work Projects (Old)", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01",
     71U, 3U, PlanStatus::ok, 5U, 2U, 3U, 10U},
    {"segment64", "C:\\aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "C:\\Users\\Alice\\Output",
     "archive.flitz", "flitz-stage-01", 74U, 3U, PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"root240",
     "C:\\aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\bbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\cccccccccccccccc"
     "ccccccccccccccccccccccccccccccccccccccccccccccc\\dddddddddddddddddddddddddd"
     "ddddddddddddddddddd",
     "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 77U, 3U, PlanStatus::ok, 8U, 2U, 3U, 13U},
    {"root241",
     "C:\\aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\bbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\cccccccccccccccc"
     "ccccccccccccccccccccccccccccccccccccccccccccccc\\dddddddddddddddddddddddddd"
     "dddddddddddddddddddd",
     "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 80U, 3U, PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"depth16", "C:\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a", "C:\\Users\\Alice\\Output", "archive.flitz",
     "flitz-stage-01", 83U, 3U, PlanStatus::ok, 20U, 2U, 3U, 25U},
    {"depth17", "C:\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a\\a", "C:\\Users\\Alice\\Output", "archive.flitz",
     "flitz-stage-01", 86U, 3U, PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"empty_roster", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 89U, 0U,
     PlanStatus::count, 0U, 0U, 0U, 0U},
    {"count65", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 89U, 65U,
     PlanStatus::count, 0U, 0U, 0U, 0U},
    {"empty_relative", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 154U,
     1U, PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"relative_backslash", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01",
     155U, 1U, PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"relative_abs", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 156U, 1U,
     PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"relative_parent", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 157U,
     1U, PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"relative_hidden", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 158U,
     1U, PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"relative_space", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 159U,
     1U, PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"directory_case_alias", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01",
     160U, 2U, PlanStatus::relative_alias, 0U, 0U, 0U, 0U},
    {"leaf_case_alias", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 162U,
     2U, PlanStatus::relative_alias, 0U, 0U, 0U, 0U},
    {"file_directory", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 164U,
     2U, PlanStatus::file_directory, 0U, 0U, 0U, 0U},
    {"file_directory_reverse", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01",
     166U, 2U, PlanStatus::file_directory, 0U, 0U, 0U, 0U},
    {"duplicate", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 168U, 2U,
     PlanStatus::duplicate, 0U, 0U, 0U, 0U},
    {"relative_max240", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 170U,
     1U, PlanStatus::ok, 5U, 7U, 1U, 13U},
    {"relative241", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 171U, 1U,
     PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"relative_depth9", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "flitz-stage-01", 172U,
     1U, PlanStatus::relative, 0U, 0U, 0U, 0U},
    {"final_path", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "sub/one", "flitz-stage-01", 173U, 3U,
     PlanStatus::leaf, 0U, 0U, 0U, 0U},
    {"stage_case_alias", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "archive.flitz", "ARCHIVE.FLITZ", 176U,
     3U, PlanStatus::leaf, 0U, 0U, 0U, 0U},
    {"final_reserved", "C:\\Users\\Alice\\Work", "C:\\Users\\Alice\\Output", "NUL.txt", "flitz-stage-01", 179U, 3U,
     PlanStatus::leaf, 0U, 0U, 0U, 0U},
    {"max_geometry", "C:\\S\\S\\S\\S\\S\\S\\S\\S\\S\\S\\S\\S\\S\\S\\S\\S",
     "C:\\D\\D\\D\\D\\D\\D\\D\\D\\D\\D\\D\\D\\D\\D\\D\\D", "archive.flitz", "flitz-stage-01", 182U, 64U, PlanStatus::ok,
     33U, 448U, 64U, 545U},
    {"absolute_dos_trailing_base_space_con", "C:\\CON .txt", "C:\\Users\\Alice\\Output", "archive.flitz",
     "flitz-stage-01", 246U, 3U, PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"absolute_dos_trailing_base_spaces_com1", "C:\\COM1  .txt", "C:\\Users\\Alice\\Output", "archive.flitz",
     "flitz-stage-01", 249U, 3U, PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"absolute_dos_trailing_base_space_lpt9", "C:\\Users\\Lpt9 .ext", "C:\\Users\\Alice\\Output", "archive.flitz",
     "flitz-stage-01", 252U, 3U, PlanStatus::absolute, 0U, 0U, 0U, 0U},
    {"absolute_dos_trailing_base_space_ordinary", "C:\\CONSOLE .txt", "C:\\Users\\Alice\\Output", "archive.flitz",
     "flitz-stage-01", 255U, 3U, PlanStatus::ok, 5U, 2U, 3U, 10U},
}};
std::array<Lexical, 55U> make() {
    std::array<Lexical, 55U> values{};
    for (std::size_t i = 0U; i < rows.size(); ++i) {
        const auto& row = rows[i];
        const auto slice = std::span(paths).subspan(row.start, row.count);
        values[i] = {row.id,         row.source,       row.destination,
                     row.final_leaf, row.staging_leaf, std::vector<std::string_view>(slice.begin(), slice.end()),
                     row.want,       row.absolute,     row.directories,
                     row.members,    row.owners};
    }
    return values;
}
}  // namespace
const std::array<Lexical, 55U> lexical = make();
}  // namespace flitzzip::clean_user_root_snapshot::fixture
