#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FalcCompiler FalcCompiler;

typedef struct {
    char** paths;
    int    count;
} FalcPathList;

typedef struct {
    int         code;
    const char* file;
    int         line;
    const char* message;
} FalcError;

typedef struct FalcAst FalcAst;

// compiler 
FalcCompiler* falc_compiler_new(int optimize, int debug, const char* runtime);
void          falc_compiler_free(FalcCompiler* c);

// returns 0 on success, negative on error
// if dst is NULL writes to stdout
int           falc_compile(FalcCompiler* c, const char* src, const char* dst);
int           falc_compile_project(FalcCompiler* c, const char* root, const char* dst_dir, FalcPathList** out);

// returns heap allocated str, caller must falc_free_string
char*         falc_compile_string(FalcCompiler* c, const char* source);

// run 
int           falc_run(const char* src, int argc, const char** argv);
int           falc_run_string(const char* source, int argc, const char** argv);

// utils 
char*         falc_output_path(const char* src, const char* dst_dir);
int           falc_is_compiled(const char* src, const char* dst_dir);
int           falc_find_sources(const char* root, FalcPathList** out);

// ast 
FalcAst*      falc_parse(const char* src);
FalcAst*      falc_parse_string(const char* source);
char*         falc_ast_to_json(FalcAst* ast);
void          falc_ast_free(FalcAst* ast);

// memory 
void          falc_free_string(char* s);
void          falc_free_path_list(FalcPathList* list);

// errors 
// thread-local last error
FalcError*    falc_last_error(void);
void          falc_clear_error(void);

#ifdef __cplusplus
}
#endif
