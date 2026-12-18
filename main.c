#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cclynx.h"
#include "ast.h"
#include "error.h"
#include "identifier.h"
#include "source.h"
#include "tokenizer.h"
#include "print-token.h"
#include "print-ast.h"
#include "print-ir.h"
#include "parser.h"
#include "warning.h"
#include "ir.h"
#include "target.h"
#include "codegen-arm64.h"
#include "type.h"
#include "version.h"


enum output_stage {
    STAGE_ASM,
    STAGE_TOKENS,
    STAGE_AST,
    STAGE_IR,
};


const char * source_filename = NULL;
enum output_stage output_stage = STAGE_ASM;
struct warning_flags warning_flags;
const struct target * target = NULL;
enum c_standard c_standard = C_STANDARD_C17;
static struct cclynx_flags flags;

static void parse_options(int argc, const char * argv[]);
static void show_usage(const char * program_name, FILE * output);


int main(const int argc, const char * argv[])
{
    warning_init_default(&warning_flags);
    flags.is_char_default_signed = true;
    target = target_default();
    parse_options(argc, argv);
    if (flags.is_char_signedness_given) {
        type_init_char(flags.is_char_default_signed);
    } else {
        type_init_char(target->is_char_signed);
    }

    for (int i = 1; i < argc; ++i) {
        if (
            strncmp(argv[i], "--", sizeof("--") - 1) == 0
            || strncmp(argv[i], "-W", sizeof("-W") - 1) == 0
            || strncmp(argv[i], "-f", sizeof("-f") - 1) == 0
            || strncmp(argv[i], "-O", sizeof("-O") - 1) == 0
            || strncmp(argv[i], "-std=", sizeof("-std=") - 1) == 0
        ) {
            continue;
        }

        source_filename = argv[i];
        break;
    }

    if (source_filename == NULL) {
        cclynx_fatal_error("FATAL ERROR: No source given!\n");
    }

    struct cclynx_context ctx;
    cclynx_init(&ctx);

    struct source source;
    source_load(&source, source_filename);

    init_keywords(&ctx.identifier_table, &ctx.pool);
    struct tokenizer_context tokenizer_ctx;
    tokenizer_init(&tokenizer_ctx, &ctx.identifier_table, &ctx.pool);

    struct token * tokens = tokenizer_tokenize_file(&tokenizer_ctx, &source);

    int exit_code = 0;

    struct ir_program ir_program;
    ir_program_init(&ir_program);

    if (tokenizer_ctx.errors.count > 0) {
        error_list_print(&tokenizer_ctx.errors);
        exit_code = 1;
        goto cleanup;
    }

    struct parser_context parser_ctx;
    parser_init_context(&parser_ctx, tokens, &ctx.pool, &ctx.global_scope, source_filename, &flags);
    parser_ctx.warning_flags = warning_flags;
    parser_ctx.standard = c_standard;

    if (output_stage == STAGE_TOKENS) {
        struct token * it = tokens;
        while (it != &eos_token) {
            print_token(it, stdout);
            it = it->next;
        }
        print_token(&eos_token, stdout);
        goto cleanup;
    }

    struct ast_node * ast = parser_parse(&parser_ctx);

    if (parser_ctx.errors.count > 0) {
        error_list_print(&parser_ctx.errors);
    }

    if (parser_ctx.has_error) {
        exit_code = 1;
        goto cleanup;
    }

    if (output_stage == STAGE_AST) {
        print_ast(ast, stdout);
        goto cleanup;
    }

    struct ir_context ir_ctx;
    ir_context_init(&ir_ctx, &ctx.pool);

    {
        struct ast_node_list * iterator = ast->content.translation_unit.list;
        while (iterator != NULL) {
            ir_program_generate(&ir_ctx, &ir_program, iterator->node);
            iterator = iterator->next;
        }
    }

    if (output_stage == STAGE_IR) {
        print_ir_program(&ir_program, stdout);
        goto cleanup;
    }

    struct codegen_context codegen_ctx;
    codegen_context_init(&codegen_ctx, target);
    codegen_arm64_generate(&codegen_ctx, &ir_program, stdout);

cleanup:
    ir_program_free(&ir_program);
    source_free(&source);
    cclynx_free(&ctx);

    return exit_code;
}


void parse_options(const int argc, const char * argv[])
{
    assert(argv != NULL);

    for(int i = 1; i < argc; ++i) {
        const char * arg = argv[i];

        if (strcmp(arg, "--emit-tokens") == 0) {
            output_stage = STAGE_TOKENS;
            continue;
        }

        if (strcmp(arg, "--emit-ast") == 0) {
            output_stage = STAGE_AST;
            continue;
        }


        if (strcmp(arg, "--emit-ir") == 0) {
            output_stage = STAGE_IR;
            continue;
        }

        if (strcmp(arg, "--emit-asm") == 0) {
            output_stage = STAGE_ASM;
            continue;
        }

        if (strcmp(arg, "--no-warnings") == 0) {
            warning_disable_all(&warning_flags);
            continue;
        }

        if (strcmp(arg, "--help") == 0) {
            show_usage(argv[0], stdout);
            exit(0);
        }

        if (strcmp(arg, "--version") == 0) {
            fprintf(stdout, "cclynx %s\n", CCLYNX_VERSION);
            exit(0);
        }

        if (strcmp(arg, "-Wall") == 0) {
            warning_enable_all(&warning_flags);
            continue;
        }

        if (strncmp(arg, "-Wno-", sizeof("-Wno-") - 1) == 0) {
            const char * name = arg + sizeof("-Wno-") - 1;
            if (*name == '\0') {
                cclynx_fatal_error("FATAL ERROR: missing warning name after -Wno-\n");
            }
            if (!warning_disable_by_name(&warning_flags, name)) {
                snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unknown warning \"%s\"\n", name);
                cclynx_fatal_error(error_message);
            }
            continue;
        }

        if (strcmp(arg, "-Wtolerant") == 0) {
            warning_apply_tolerant(&warning_flags);
            continue;
        }

        if (strncmp(arg, "--target=", sizeof("--target=") - 1) == 0) {
            const char * triple = arg + sizeof("--target=") - 1;
            target = target_find(triple);
            if (target == NULL) {
                snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unsupported target \"%s\", supported: %s\n", triple, target_supported_triples());
                cclynx_fatal_error(error_message);
            }
            continue;
        }

        if (strcmp(arg, "-fsigned-char") == 0) {
            flags.is_char_signedness_given = true;
            flags.is_char_default_signed = true;
            continue;
        }

        if (strcmp(arg, "-funsigned-char") == 0) {
            flags.is_char_signedness_given = true;
            flags.is_char_default_signed = false;
            continue;
        }

        if (strcmp(arg, "-fallow-return-void-expression") == 0) {
            flags.allow_return_void_expression = true;
            continue;
        }

        if (strncmp(arg, "-std=", sizeof("-std=") - 1) == 0) {
            const char * name = arg + sizeof("-std=") - 1;
            if (strcmp(name, "c17") != 0) {
                snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unsupported standard \"%s\", only c17 is available\n", name);
                cclynx_fatal_error(error_message);
            }
            c_standard = C_STANDARD_C17;
            continue;
        }

        if (strcmp(arg, "-Oas-is") == 0) {
            continue;
        }

        if (strncmp(arg, "-O", sizeof("-O") - 1) == 0) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unsupported optimization level \"%s\", only -Oas-is is available\n", arg);
            cclynx_fatal_error(error_message);
        }

        if (strncmp(arg, "--", sizeof("--") - 1) == 0 || strncmp(arg, "-f", sizeof("-f") - 1) == 0) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unknown option \"%s\"\n", arg);
            cclynx_fatal_error(error_message);
        }

        if (strncmp(arg, "-W", sizeof("-W") - 1) == 0) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unknown warning option \"%s\"\n", arg);
            cclynx_fatal_error(error_message);
        }
    }
}

void show_usage(const char * program_name, FILE * output)
{
    assert(program_name != NULL);
    assert(output != NULL);

    fprintf(output, "Usage: %s [options] path\n\n\n", program_name);
    fprintf(output, "OPTIONS\n");
    fprintf(output, "\t--help\n\t    Show this message.\n\n");
    fprintf(output, "\t--version\n\t    Show the compiler version.\n\n");
    fprintf(output, "\t--emit-tokens\n\t    Produces tokens.\n\n");
    fprintf(output, "\t--emit-ast\n\t    Produces abstract syntax tree.\n\n");
    fprintf(output, "\t--emit-ir\n\t    Produces intermediate representation.\n\n");
    fprintf(output, "\t--emit-asm\n\t    Produces assembly (default).\n\n");
    fprintf(output, "\t--no-warnings\n\t    Suppress all warning messages.\n\n");
    fprintf(output, "\t-Wall\n\t    Enable all warnings.\n\n");
    fprintf(output, "\t-Wno-<name>\n\t    Disable a specific warning or category.\n\n");
    fprintf(output, "\t-Wtolerant\n\t    Suppress noisy warnings (signedness, redundant, empty translation unit).\n\n");
    fprintf(output, "\t--target=<triple>\n\t    Generate code for the target: %s (default: %s).\n\n", target_supported_triples(), target_default()->triple);
    fprintf(output, "\t-fsigned-char\n\t    Treat plain 'char' as signed (default on arm64-apple-darwin).\n\n");
    fprintf(output, "\t-funsigned-char\n\t    Treat plain 'char' as unsigned (default on aarch64-linux-gnu and aarch64-none-elf).\n\n");
    fprintf(output, "\t-fallow-return-void-expression\n\t    Accept 'return f();' in a void function when f returns void (gcc/clang compatibility).\n\n");
    fprintf(output, "\t-std=<standard>\n\t    Language standard: c17 (default).\n\n");
    fprintf(output, "\t-Oas-is\n\t    Translate the program as written, without optimizations (default).\n\n");
}
