#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#include <cstdio>
#include <cstdlib>
#include <exception>

namespace {

void invalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) {
    std::fprintf(stderr, "invalid parameter (out-of-bounds access)\n");
    std::_Exit(3);
}

void reportTerminate() {
    if (const std::exception_ptr pending = std::current_exception()) {
        try {
            std::rethrow_exception(pending);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "uncaught exception: %s\n", error.what());
        } catch (...) {
            std::fprintf(stderr, "uncaught exception\n");
        }
    } else {
        std::fprintf(stderr, "std::terminate called\n");
    }
    std::fflush(stderr);
    std::_Exit(3);
}

const bool kQuietFailures = [] {
    std::set_terminate(reportTerminate);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _set_invalid_parameter_handler(invalidParameter);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    return true;
}();

}  // namespace
#endif
