# VisionMaster Personal

基于 **Qt 6**、**QtNodes** 与 **Python / OpenCV** 构建的节点式机器视觉开发与调试工作台（当前版本：`V2.0`）。  
采用 Apple Daylight 浅色界面与独立预览分析面板，支持实时调参、常驻 Python 工作进程执行、工程文件保存，以及面向外部 AI Agent 的本地 HTTP 调试接口。

## 界面预览

### 流程画布与执行状态
![流程画布与节点状态预览](docs/canvas-overview.png)

### 图像预览、直方图通道与参数辅助
![图像预览与分析检查器](docs/preview-analytics.png)

---

## 核心特性

1. **71 个内置节点（14 大类别）**
   - **输入（3）**：图片（`Picture`）、视频（`Video`）、实时摄像头（`Camera`）
   - **颜色与通道（9）**：转灰度、颜色空间转换、通道拆分/合并、直方图均衡、`CLAHE`、归一化、直方图统计与反向投影
   - **滤波与形态学（7）**：高斯/中值/双边/均值滤波、腐蚀/膨胀/形态学组合操作
   - **图像变换（5）**：镜像、旋转、缩放、边界扩展、`ROI` 区域裁剪
   - **分割与掩膜（8）**：阈值与自适应大津阈值、范围掩膜、逐位与/或、泛洪填充、连通域统计、`GrabCut`、分水岭分割
   - **轮廓与绘图（11）**：查找轮廓、多边形近似、轮廓面积/周长/点关系/外接矩形与旋转矩形、矩阵/轮廓/折线绘制
   - **特征、定位与测量（8）**：`Canny` 边缘、梯度/哈里斯/距离变换响应、角点、线段、圆检测、几何模板定位、尺寸测量、极值位置
   - **运动与识别（10）**：`CamShift`、稠密/稀疏光流、`MOG2` 背景分离、`YOLO` 推理、`OCR` 文字识别、单/多二维码解码、`ONNX` 模型推理、`NMS` 抑制
   - **标定与自定义（10）**：相机标定、图像与点去畸变、新相机矩阵计算、`solvePnP` / `RANSAC`、`Rodrigues`、三维投影与坐标轴绘制、自定义 Python 函数脚本节点

2. **高性能常驻进程与公共基类**
   - 内置常驻 Python 工作进程池（`python_worker_daemon.py`），预加载 `cv2` 与 `numpy`，消除每次运行算子的冷启动延迟。
   - 提供单图 CV 节点公共基类 `src/shared/CvNodeBase.h`，统一封装进程通信、Base64 图像编解码、耗时统计、异常上报与属性控件生成。

3. **视觉开发与图像分析辅助**
   - **预览交互工具**：鼠标框选 `ROI`（一键复制坐标或直接写回/新建 `RoiCrop` 节点）、两点测距（像素长度与角度）、RGB/HSV 像素数值与坐标取样点击复制。
   - **图像检视与对比**：`A/B` 分割线左右拖动对比、预览页按住 `Space` 瞬时切回原图对比、`256` 级四曲线直方图与通道切换（复合 / `R` / `G` / `B` / 灰度）。
   - **执行状态与参数辅助**：节点卡片显示耗时（`ms`）、旁路虚线框与异常红框；支持节点临时旁路透传、一键恢复默认参数、常用参数预设保存与加载，以及可展开的画布执行日志抽屉。

4. **高效画布交互与会话保护**
   - **快速建点**：画布空白处按 `Tab` 或双击空白弹出关键词/别名搜索框；从端口拖线到空白处松手仅筛选端口类型兼容的目标节点并自动建点连线。
   - **工程持久化**：支持 `.vmflow` 工程与 `.vmtemplate` 子图模板导入/导出、文件夹批量处理导出，并提供最近文件列表、窗口几何记忆、定时自动保存与异常退出恢复提示。

5. **本地 AI 协作调试接口**
   - 应用启动后自动开启本地环回 HTTP 服务（仅监听 `127.0.0.1`），可供 AI 编程助手读取流程拓扑、节点参数与执行日志，修改算子参数、切换旁路或抓取实时界面和节点图像。

---

## 快速使用与安装指南

### 方式一：直接使用编译产物（面向最终用户）

如果您下载了发布压缩包（或自行编译输出目录，如 `VisionMasterPersonal.exe` 所在文件夹）：

1. 解压压缩包至任意**无只读限制的本地目录**。
2. 双击运行 `VisionMasterPersonal.exe`。
3. 如使用 `YOLO` 推理节点或首次使用 `OCR` 模型，请参考下方模型说明提前准备模型权重或保持首次模型下载联网环境。

---

### 方式二：从源码编译构建（面向开发者）

> **当前构建配置说明**：`CMakeLists.txt` 目前针对 **Windows 10/11 (x64) + MSVC** 编写（使用了 `/utf-8`、`python313.dll` 复制与 `windeployqt` 自动打包逻辑）。如需在其他平台编译，需自行调整 `CMakeLists.txt` 中的打包步骤。

#### 1. 环境准备

- **操作系统**：Windows 10 / 11 (x64)
- **编译器**：Visual Studio 2022（需安装「使用 C++ 的桌面开发」工作负载）
- **构建工具**：CMake >= 3.21
- **Qt**：Qt 6.8+（MSVC 2022 64-bit，需包含模块：`Widgets`、`Multimedia`、`OpenGLWidgets`、`Network`）
- **Python**：Python 3.13 (x64)（需包含开发头文件 `Development.Embed`、标准库与 `python313.dll`）
- **可选（使用 `YOLO` 节点时）**：如 `YOLO` 依赖的 `ultralytics` 环境与主 Python 分离，可在 CMake 配置时通过 `-DYOLO_PYTHON_EXECUTABLE=<路径>` 指定（默认自动探测 `<Python根目录>/envs/yolov8n/python.exe`）。

#### 2. 获取源码

```bash
git clone https://github.com/GuXioyu/vision_tool.git
cd vision_tool
```

#### 3. 配置与编译（CMake）

请将命令中的 Qt 与 Python 路径替换为您的本机路径：

```powershell
# 1. CMake 配置
cmake -S . -B build/release `
  -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" `
  -DPython3_EXECUTABLE="C:/Python313/python.exe"

# 2. 编译 Release 版本并自动部署 Python 运行库、依赖包与 Qt DLL
cmake --build build/release --config Release --target VisionMasterPersonal --parallel
```

> **提示**：构建的 `POST_BUILD` 阶段会自动根据 `requirements.txt` 安装 `numpy==2.3.5`、`opencv-python==4.13.0.92`、`paddleocr==3.7.0`、`paddlepaddle==3.3.1` 到输出目录的 `python_packages/` 中，并运行 `windeployqt` 复制 Qt 运行库。完整打包结束后即可直接运行生成的 `VisionMasterPersonal.exe`。

#### 4. 运行单元测试（可选）

若您希望在本地验证全部 Python 视觉算子模块，可先在当前 Python 环境中安装测试依赖后运行 `pytest`：

```powershell
pip install -r requirements.txt pytest
pytest -p no:cacheprovider tests
```

---

## 常用交互与快捷键

| 场景 | 操作 / 快捷键 | 说明 |
| --- | --- | --- |
| 流程画布 | `Tab` / 双击空白 | 弹出节点快速搜索与添加框 |
| 流程画布 | 从端口拖线至空白处松手 | 仅筛选兼容端口节点并自动建点连线 |
| 流程画布 | 单击节点 | 进入该节点大图预览与参数检查器 |
| 流程画布 | 右键节点 | 查看参数、切换旁路、恢复默认、复制/分组或删除 |
| 流程画布 | `Ctrl + O / S / Shift+S` | 打开、保存、另存为 `.vmflow` 工程 |
| 流程画布 | `Ctrl + Z / Y / C / V / X / D` | 撤销、重做、复制、粘贴、剪切、创建副本 |
| 流程画布 | `?` / `F1` | 打开快捷键与交互速查面板 |
| 图像预览 | 滚轮 / 左键拖拽 | 以鼠标为锚点平滑缩放 / 浏览平移 |
| 图像预览 | 按住 `Space`（空格） | 瞬时切换查看输入原图，松开恢复结果 |
| 图像预览 | 顶栏模式切换 | 支持浏览、`ROI` 框选、两点测距、`A/B` 分割线对比 |
| 图像预览 | 单击像素 | 复制光标处像素坐标、`RGB` 与 `HSV` 数值 |
| 图像预览 | `Esc` | 返回流程画布 |

---

## 本地 AI 调试接口说明

程序运行期间会在本地写入连接发现文件：
- **路径**：`%LOCALAPPDATA%\VisionMasterPersonal\ai_debug_server.json`
- **内容**：包含进程 `pid`、随机分配的本地端口及 `baseUrl`（例如 `http://127.0.0.1:18765`）与接口列表。

常用端点一览：

- **只读查看**：
  - `GET /api/health`：服务健康检查与发现路径
  - `GET /api/catalog`：全部可用节点类型与别名目录
  - `GET /api/state`：当前页面、视角、全部节点坐标/端口/参数/状态/耗时与旁路标记
  - `GET /api/logs?level=all|ok|warning|error|bypass&limit=100`：查询节点运行日志与错误统计
  - `GET /api/nodes/<id>/image?kind=out|in&port=0`：导出任意节点输出或输入图像（PNG）
  - `GET /api/ui/screenshot`：截取当前窗口实时渲染画面（PNG）
- **流程控制与调参**：
  - `POST /api/flow/clear`、`POST /api/flow/save`、`POST /api/flow/load`
  - `POST /api/nodes`、`PATCH /api/nodes/<id>`、`DELETE /api/nodes/<id>`
  - `POST /api/nodes/<id>/bypass`、`POST /api/nodes/<id>/reset`
  - `POST /api/connections`、`DELETE /api/connections`
  - `POST /api/preview/<id>`、`POST /api/preview/close`、`POST /api/view/fit`、`POST /api/logs/clear`

---

## 目录结构概览

```text
VisionMasterPersonal/
├── CMakeLists.txt              # 构建、Python 运行库与 windeployqt 部署配置
├── LICENSE                     # MIT 开源协议
├── README.md                   # 项目说明与使用文档
├── requirements.txt            # Python 算子运行时依赖清单
├── docs/                       # 界面预览截图
├── src/
│   ├── main.cpp                # 主窗口、画布交互、预览页及本地 AI 接口路由
│   ├── PythonProcessEnvironment.* # 常驻 Python 进程池调度封装
│   ├── shared/
│   │   ├── CvNodeBase.h        # 单图 CV 节点公共基类
│   │   ├── cv_image_ops.py     # 通用 OpenCV 图像处理入口
│   │   └── python_worker_daemon.py # 常驻 Python 守护进程
│   ├── ui/                     # Apple 浅色样式、画笔、直方图/日志组件、AI 服务与遥测存储
│   ├── workflow/               # .vmflow/.vmtemplate 工程序列化与批量处理
│   └── <category>/             # 各类别视觉算法节点与对应 Python 实现
├── tests/                      # 算子 Python 单元测试套件
└── third_party/nodeeditor/     # QtNodes 节点编辑器源码（含本地化扩展）
```

---

## 扩展新视觉节点

若需基于公共基类新增单个图像输入/输出算子：

1. 在 `src/shared/cv_image_ops.py` 中添加对应的 Python 算子函数与操作分支。
2. 新建节点头文件与源文件，继承 `CvWorkerNodeBase`（参考 [GaussianBlurNode.h](src/filtering/GaussianBlurNode.h) 与 [GaussianBlurNode.cpp](src/filtering/GaussianBlurNode.cpp)），在构造函数中使用 `addIntParam` / `addDoubleParam` / `addChoiceParam` / `addBoolParam` 声明参数，并在 `populateRequest` 中填充 JSON 请求字段。
3. 将新文件加入 `CMakeLists.txt` 并在 `src/main.cpp` 的 `NodeCatalog` 中完成注册即可自动接入常驻进程池、属性面板、耗时统计与 AI 接口。

---

## 开源协议

本项目自有源码采用 [MIT License](LICENSE) 开源；工程所依赖的第三方组件与运行库（包括但不限于 `Qt 6`、`QtNodes`、`OpenCV`、`PaddleOCR`、`PaddlePaddle` 等）分别遵循其各自开源协议。
