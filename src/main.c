#include <stdio.h>
#include <stdlib.h>
#include "parser.h"
#include "evaluator.h"
#include "environment.h"

int main(void) {
    const char* source =
        // ----- 1. 短路逻辑（测试 && 左假短路 和 || 左真短路）-----
        "func short_circuit: | int {\n"
        "    var int a = 5;\n"
        "    var bool ok1 = (a == 5) && (a == 5);\n"
        "    var bool ok2 = (a == 6) || (a == 5);\n"
        "    var bool ok3 = (a == 5) || (1/0 == 0);  // || 左真，短路，不除零\n"
        "    var bool ok4 = (a == 6) && (1/0 == 0);  // && 左假，短路，不除零（但值为假）\n"
        "    // 只依赖 ok1、ok2、ok3 作为通过条件，ok4 只用于验证短路不崩溃\n"
        "    if (ok1 && ok2 && ok3) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 2. 类型提升（half + int -> int，再赋给 f64）-----
        "func promote: | int {\n"
        "    var half h = 10;\n"
        "    var int i = 20;\n"
        "    var f64 d = h + i;\n"
        "    if (d == 30.0) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 3. 常量赋值检测（修改常量应报错并保持原值）-----
        "func const_test: | int {\n"
        "    const int C = 100;\n"
        "    var int old = C;\n"
        "    C = 200;              // 运行时错误，但求值器会继续，C仍为100\n"
        "    if (C == old) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 4. 数组越界检测（越界访问返回 nl）-----
        "func bound_test: | int {\n"
        "    var ary arr int = {1, 2, 3};\n"
        "    var int val = arr[5];      // 越界，返回 nl\n"
        "    if (val == nl) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 5. 作用域屏蔽（内层参数屏蔽外层）-----
        "func outer: int x | int {\n"
        "    var int y = x + 1;\n"
        "    func inner: int x | int {\n"
        "        return x + 1;\n"
        "    }\n"
        "    return y + inner(5);\n"
        "}\n"
        "func scope_test: | int {\n"
        "    var int result = outer(10);\n"
        "    if (result == 17) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 6. nl 作为条件（假）和数值（0）-----
        "func nl_test: | int {\n"
        "    var nl a = nl;\n"
        "    var int b = a + 5;      // nl视为0\n"
        "    if (b == 5) then {\n"
        "        if (a) then {      // nl为假\n"
        "            return 1;\n"
        "        } else {\n"
        "            return 0;\n"
        "        }\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 7. 复合赋值与位运算 -----
        "func compound: | int {\n"
        "    var int x = 5;\n"
        "    x += 3;\n"
        "    x *= 2;\n"
        "    x %= 4;\n"
        "    var int y = 10;\n"
        "    y -= x;\n"
        "    y <<= 1;\n"
        "    y >>= 1;\n"
        "    if (y == 10) then {  // 计算得 10-((5+3)*2 %4) = 10-0 = 10，移位后不变\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 8. 数组拼接与索引访问 -----
        "func concat_test: | int {\n"
        "    var ary a int = {1, 2};\n"
        "    var ary b int = {3, 4};\n"
        "    var ary c int = a + b;\n"
        "    if (c.size == 4 && c[0]==1 && c[1]==2 && c[2]==3 && c[3]==4) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 9. while 和 count 循环混合 -----
        "func loop_mixed: | int {\n"
        "    var int sum = 0;\n"
        "    var int i = 0;\n"
        "    while i < 3 {\n"
        "        sum = sum + i;\n"
        "        i = i + 1;\n"
        "    }\n"
        "    count 4 : {\n"
        "        sum = sum + 1;\n"
        "    }\n"
        "    if (sum == (0+1+2) + 4) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 10. 前置/后置自增自减的表达式混合 -----
        "func incdec: | int {\n"
        "    var int a = 5;\n"
        "    var int b = ++a + a--;\n"
        "    if (b == 12 && a == 5) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 11. 多返回值（返回数组）并索引访问 -----
        "func multi: int x, int y | int, int {\n"
        "    return x+y, x-y;\n"
        "}\n"
        "func multi_test: | int {\n"
        "    var ary r int = multi(7, 3);\n"
        "    if (r[0] == 10 && r[1] == 4) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- 12. 精确的类型转换（使用整数避免浮点误差）-----
        "func cast_precise: | int {\n"
        "    var int a = 10;\n"
        "    var f64 b = (f64)a / 2.0;\n"
        "    var int c = (int)(b * 2.0);\n"
        "    if (c == 10) then {\n"
        "        return 0;\n"
        "    } else {\n"
        "        return 1;\n"
        "    }\n"
        "}\n"
        "\n"
        // ----- main: 汇聚所有测试，返回失败计数 -----
        "func main: | int {\n"
        "    var int total = 0;\n"
        "    total = total + short_circuit();\n"
        "    total = total + promote();\n"
        "    total = total + const_test();\n"
        "    total = total + bound_test();\n"
        "    total = total + scope_test();\n"
        "    total = total + nl_test();\n"
        "    total = total + compound();\n"
        "    total = total + concat_test();\n"
        "    total = total + loop_mixed();\n"
        "    total = total + incdec();\n"
        "    total = total + multi_test();\n"
        "    total = total + cast_precise();\n"
        "    return total;\n"
        "}\n";

    // 打印源代码
    printf("===== Fox Program Source =====\n%s===============================\n\n", source);

    Parser parser;
    if (!parser_init(&parser, source)) {
        fprintf(stderr, "Parser init failed\n");
        return 1;
    }

    ProgramNode* prog = parse_program(&parser);
    if (parser.had_error) {
        fprintf(stderr, "Parse errors occurred.\n");
        free_ast((AstNode*)prog);
        return 1;
    }

    // 可选：打印 AST（可注释掉以减少输出）
    printf("===== Abstract Syntax Tree =====\n");
    print_ast((AstNode*)prog, 0);
    printf("================================\n\n");

    Environment* env = env_init();
    eval((AstNode*)prog, env);

    // 打印已注册函数
    printf("===== Registered Functions =====\n");
    Function* f = env->funcs;
    while (f) {
        printf("  %s (params=%d, returns=%d)\n", f->name, f->param_count, f->return_count);
        f = f->next;
    }
    printf("================================\n\n");

    Function* main_func = env_get_function(env, "main");
    if (main_func) {
        CallNode call;
        call.type = AST_FUNC_CALL;
        call.name = "main";
        call.args = NULL;
        call.arg_count = 0;
        Object result = eval((AstNode*)&call, env);

        if (result.type == INT) {
            printf("main returned %d\n", result.value.i32);
            if (result.value.i32 == 0) {
                printf("All tests passed!\n");
            }
            else {
                printf("Some tests failed (code %d)\n", result.value.i32);
            }
        }
        else {
            printf("main returned non-integer (type %d)\n", result.type);
        }
    }
    else {
        printf("No main function found.\n");
    }

    env_free(env);
    free_ast((AstNode*)prog);
    return 0;
}