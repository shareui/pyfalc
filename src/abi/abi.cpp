#include "abi.hpp"
#include "lexer.hpp"
#include "parser.hpp"
#include "typechecker.hpp"
#include "optimizer.hpp"
#include "codegen.hpp"

#include <cstring>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <iostream>
#include <vector>
#include <string>

namespace fs = std::filesystem;

struct ErrorState {
    int code = 0;
    std::string file;
    int line = 0;
    std::string message;
    FalcError pub;    // pointers into the strings above

    void set(int c, const std::string& f, int l, const std::string& msg) {
        code = c; file = f; line = l; message = msg;
        pub.code = code;
        pub.file = this->file.c_str();
        pub.line = this->line;
        pub.message = this->message.c_str();
    }

    void clear() { code = 0; file.clear(); line = 0; message.clear(); }
};

static thread_local ErrorState tl_error;

static void setError(int code, const std::string& file, int line, const std::string& msg) {
    tl_error.set(code, file, line, msg);
}

static void clearError() {
    tl_error.clear();
}

// error codes
static constexpr int FALC_ERR_PARSE  = -1;
static constexpr int FALC_ERR_TYPE   = -2;
static constexpr int FALC_ERR_IMPORT = -3;
static constexpr int FALC_ERR_EXPORT = -4;
static constexpr int FALC_ERR_RECUR  = -5;
static constexpr int FALC_ERR_IO     = -6;

struct FalcCompiler {
    bool optimize;
    bool debug;
    std::string runtime; // "inline" "import"
};

struct FalcAst {
    falc::Program prog;
    std::string   filename;
};

static char* dupStr(const std::string& s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    if (p) std::memcpy(p, s.c_str(), s.size() + 1);
    return p;
}

static std::string readFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open: " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static falc::Program parseSource(const std::string& src, const std::string& filename) {
    falc::Lexer lexer(src);
    falc::Parser parser(lexer.tokenize());
    return parser.parse();
}

static std::string compileSource(
    const std::string& src,
    const std::string& filename,
    bool optimize,
    bool debug
) {
    auto prog = parseSource(src, filename);

    falc::TypeChecker tc(filename);
    tc.check(prog);

    if (optimize) {
        falc::Optimizer opt;
        opt.run(prog);
    }

    falc::CodegenOptions opts;
    opts.debug = debug;
    falc::Codegen cg(opts);
    return cg.generate(prog);
}

// convert source path to output path
static fs::path outputPath(const fs::path& src, const fs::path& dstDir) {
    fs::path rel = src.filename();
    return dstDir / rel.replace_extension(".py");
}

// recur find all .fin
static std::vector<fs::path> findFalcSources(const fs::path& root) {
    std::vector<fs::path> result;
    if (!fs::exists(root)) return result;
    for (auto& entry : fs::recursive_directory_iterator(root)) {
        if (entry.is_regular_file() && entry.path().extension() == ".fin") {
            result.push_back(entry.path());
        }
    }
    return result;
}

static FalcPathList* makePathList(const std::vector<std::string>& paths) {
    auto* list = static_cast<FalcPathList*>(std::malloc(sizeof(FalcPathList)));
    list->count = static_cast<int>(paths.size());
    list->paths = static_cast<char**>(std::malloc(paths.size() * sizeof(char*)));
    for (size_t i = 0; i < paths.size(); i++) {
        list->paths[i] = dupStr(paths[i]);
    }
    return list;
}

// run py script via system python3
static int runPython(const std::string& pyCode, int argc, const char** argv) {
    // write to temp file
    auto tmpPath = fs::temp_directory_path() / "falc_run_tmp.py";
    {
        std::ofstream f(tmpPath);
        if (!f) return FALC_ERR_IO;
        f << pyCode;
    }

    std::string cmd = "python3 " + tmpPath.string();
    for (int i = 0; i < argc; i++) {
        cmd += " ";
        cmd += argv[i];
    }

    int ret = std::system(cmd.c_str());
    fs::remove(tmpPath);
    return WEXITSTATUS(ret);
}

#define FALC_TRY(expr, fallback) \
    do { \
        try { expr; } \
        catch (const falc::LexError& e) {   setError(FALC_ERR_PARSE,  "", e.line,  e.what()); return fallback; } \
        catch (const falc::ParseError& e) { setError(FALC_ERR_PARSE,  "", e.line,  e.what()); return fallback; } \
        catch (const falc::TypeError& e) {  setError(FALC_ERR_TYPE,   e.file, e.line, e.what()); return fallback; } \
        catch (const falc::RecurError& e) { setError(FALC_ERR_RECUR,  "", e.line,  e.what()); return fallback; } \
        catch (const falc::ExportError& e){ setError(FALC_ERR_EXPORT, "", e.line,  e.what()); return fallback; } \
        catch (const falc::ImportError& e){ setError(FALC_ERR_IMPORT, "", e.line,  e.what()); return fallback; } \
        catch (const std::exception& e) {   setError(FALC_ERR_IO,     "", 0,       e.what()); return fallback; } \
    } while (0)

// c abi

extern "C" {

FalcCompiler* falc_compiler_new(int optimize, int debug, const char* runtime) {
    auto* c = new FalcCompiler();
    c->optimize = optimize != 0;
    c->debug    = debug    != 0;
    c->runtime  = runtime ? runtime : "inline";
    return c;
}

void falc_compiler_free(FalcCompiler* c) {
    delete c;
}

int falc_compile(FalcCompiler* c, const char* src, const char* dst) {
    if (!c || !src) { setError(FALC_ERR_IO, "", 0, "null argument"); return FALC_ERR_IO; }
    clearError();

    std::string py;
    FALC_TRY({
        std::string source = readFile(src);
        py = compileSource(source, src, c->optimize, c->debug);
    }, FALC_ERR_IO);

    if (dst == nullptr) {
        std::cout << py;
        return 0;
    }

    FALC_TRY({
        fs::create_directories(fs::path(dst).parent_path());
        std::ofstream f(dst);
        if (!f) throw std::runtime_error(std::string("cannot write: ") + dst);
        f << py;
    }, FALC_ERR_IO);

    return 0;
}

int falc_compile_project(FalcCompiler* c, const char* root, const char* dst_dir, FalcPathList** out) {
    if (!c || !root || !dst_dir || !out) {
        setError(FALC_ERR_IO, "", 0, "null argument"); return FALC_ERR_IO;
    }
    clearError();

    std::vector<std::string> compiled;
    FALC_TRY({
        auto sources = findFalcSources(root);
        fs::path dst(dst_dir);
        for (auto& src : sources) {
            auto dstPath = outputPath(src, dst);
            std::string source = readFile(src.string());
            std::string py = compileSource(source, src.string(), c->optimize, c->debug);
            fs::create_directories(dstPath.parent_path());
            std::ofstream f(dstPath);
            if (!f) throw std::runtime_error("cannot write: " + dstPath.string());
            f << py;
            compiled.push_back(dstPath.string());
        }
    }, FALC_ERR_IO);

    *out = makePathList(compiled);
    return 0;
}

char* falc_compile_string(FalcCompiler* c, const char* source) {
    if (!c || !source) { setError(FALC_ERR_IO, "", 0, "null argument"); return nullptr; }
    clearError();

    std::string py;
    FALC_TRY({
        py = compileSource(source, "<string>", c->optimize, c->debug);
    }, nullptr);

    return dupStr(py);
}

int falc_run(const char* src, int argc, const char** argv) {
    if (!src) { setError(FALC_ERR_IO, "", 0, "null src"); return FALC_ERR_IO; }
    clearError();

    std::string py;
    FALC_TRY({
        std::string source = readFile(src);
        py = compileSource(source, src, true, false);
    }, FALC_ERR_IO);

    return runPython(py, argc, argv);
}

int falc_run_string(const char* source, int argc, const char** argv) {
    if (!source) { setError(FALC_ERR_IO, "", 0, "null source"); return FALC_ERR_IO; }
    clearError();

    std::string py;
    FALC_TRY({
        py = compileSource(source, "<string>", true, false);
    }, FALC_ERR_IO);

    return runPython(py, argc, argv);
}

char* falc_output_path(const char* src, const char* dst_dir) {
    if (!src || !dst_dir) return nullptr;
    auto p = outputPath(fs::path(src), fs::path(dst_dir));
    return dupStr(p.string());
}

int falc_is_compiled(const char* src, const char* dst_dir) {
    if (!src || !dst_dir) return 0;
    auto dst = outputPath(fs::path(src), fs::path(dst_dir));
    if (!fs::exists(dst))  return 0;
    if (!fs::exists(src))  return 0;
    return fs::last_write_time(dst) >= fs::last_write_time(src) ? 1 : 0;
}

int falc_find_sources(const char* root, FalcPathList** out) {
    if (!root || !out) { setError(FALC_ERR_IO, "", 0, "null argument"); return FALC_ERR_IO; }
    clearError();

    auto sources = findFalcSources(root);
    std::vector<std::string> paths;
    for (auto& p : sources) paths.push_back(p.string());
    *out = makePathList(paths);
    return 0;
}

FalcAst* falc_parse(const char* src) {
    if (!src) { setError(FALC_ERR_IO, "", 0, "null src"); return nullptr; }
    clearError();

    FalcAst* ast = nullptr;
    FALC_TRY({
        std::string source = readFile(src);
        auto* a = new FalcAst();
        a->filename = src;
        a->prog = parseSource(source, src);
        ast = a;
    }, nullptr);

    return ast;
}

FalcAst* falc_parse_string(const char* source) {
    if (!source) { setError(FALC_ERR_IO, "", 0, "null source"); return nullptr; }
    clearError();

    FalcAst* ast = nullptr;
    FALC_TRY({
        auto* a = new FalcAst();
        a->filename = "<string>";
        a->prog = parseSource(source, "<string>");
        ast = a;
    }, nullptr);

    return ast;
}

char* falc_ast_to_json(FalcAst* ast) {
    if (!ast) return nullptr;
    std::ostringstream ss;
    ss << "{\"file\":\"" << ast->filename << "\","
       << "\"stmts\":" << ast->prog.stmts.size() << "}";
    return dupStr(ss.str());
}

void falc_ast_free(FalcAst* ast) {
    delete ast;
}

void falc_free_string(char* s) {
    std::free(s);
}

void falc_free_path_list(FalcPathList* list) {
    if (!list) return;
    for (int i = 0; i < list->count; i++) {
        std::free(list->paths[i]);
    }
    std::free(list->paths);
    std::free(list);
}

FalcError* falc_last_error(void) {
    if (tl_error.code == 0) return nullptr;
    return &tl_error.pub;
}

void falc_clear_error(void) {
    clearError();
}

}
