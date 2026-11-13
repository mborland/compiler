//type:cn
//options:--c++20
//use_system_includes: true
//require:BACK_END_TYPE 3
// The reproducer of W4 (M6.1b): the implicit copy of a
// recursive_directory_iterator copies a std::shared_ptr of a private class
// (an explicitly defaulted copy constructor of an extern template instance, which the
// writer used to mark inline-only, so that no body was emitted and the program
// failed at link time with an undefined reference).  It is emitted now, and it
// needs the reference count update, whose atomic builtin is not supported
// yet: the compilation fails loudly (the library names the dropped
// definition) instead of linking.
#include <filesystem>
int main() {
  std::filesystem::recursive_directory_iterator a("."), b = a;
  return a == b ? 0 : 1;
}
