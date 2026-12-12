# 灵动点

CH-FLOAT-001..003，Figma 44:438、44:748。三槽快捷操作与重复选择互换。大小和透明度沿用旧版六档与五档。全局绘制、贴边及手势命中尚待适配。

Apache-2.0。使用主仓 sdk/include/cube_plugin.h。主机检查命令为 `clang -Wall -Wextra -Werror -I../../sdk/include tests.c -o /tmp/floating_dot && /tmp/floating_dot`。

开发中，仅主机模型测试。缺少已核验的目标适配器，构建器禁止打包。
