# PartnerDrive 0.3.0 · 历史快照

核对当前车驾驶任务的开发版本，保留了早期诊断接口。

只保留源码及模拟测试。开发版包含诊断功能，请勿在游戏中使用。 [当前版本与安装说明](https://github.com/kazby/PartnerDrive/tree/main)。

归档时统一了构建脚本，去除了本地路径。用 Visual Studio 2022 的 x64 C++ 工具链运行 `build.cmd test`。旧版实机日志和个人配置未收录。

为去除本机目录，早期诊断功能的采样路径改为相对目录 `.\PartnerDriveData`。下方校验值对应归档前的原件，路径调整后的构建会产生不同的校验值。

原始插件 SHA-256 为 `eb570f011ff31d037d99e166f822b188e918d8602cfd7c5ed4af41705fbf9414`。

[依赖和许可](SOURCES.md)
