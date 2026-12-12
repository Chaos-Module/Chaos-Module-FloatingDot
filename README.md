# 灵动点

P67 3.101.043，CH-FLOAT-001..003。基于 Figma 44:438 和 44:748。六档大小、五档透明度与三槽九项，重复选择自动交换。配置仅在写入成功时更新，切换后同步浮层标签。菜单与电量环由共享组件绘制，系统层和定时器由宿主管理。

经项目权利人授权移入 WenHuaYiYang/Chaos-Module b2dcd6b9 的 supervisor/src/floating_ball/model.rs。沿用 DOT1、DOT2 解码和四边吸附、相对位置、槽位交换。长按 450 毫秒后拖动，松手保存。旧六字节 Cube 配置保留，首次拖动后升级到九字节。主仓运行 `python tests/run_native_checks.py`。
