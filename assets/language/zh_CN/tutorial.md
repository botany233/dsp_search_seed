# 戴森球计划种子搜索查看器使用说明
在戴森球计划中，每个存档的星区地图由(种子id，恒星数量，资源倍率)唯一确定。其中资源倍率只影响单个矿脉的储量，不影响矿脉位置和数量。由于不同地图的资源分布差异巨大，上到气巨双卫双珍奇的完美开局，下到全星区30磁石0水世界0樱林海的赛博牢房，二者游戏体验截然不同。

基于此，搜种器应运而生，通过还原游戏算法中星系生成部分，以寻找满足特定条件的种子。本搜种器经过多个版本更新，是目前已知唯一一个实现矿脉数量和矿脉储量完美还原的搜种器。同时内置了种子信息查看和导出的相关功能。

本项目完全开源，欢迎来点个star~

项目仓库：[dsp_search_seed](https://github.com/botany233/dsp_search_seed)

## 种子搜索教程
### UI界面
点击左侧放大镜符号进入种子搜索界面。点击顶部的“搜索参数”设置资源倍率和黑雾，范围搜索还可设置种子 ID 和恒星数的范围。当前参数显示在顶部，同一区域可切换“范围搜索/二次搜索”和“基础模式/高级模式”。在中间编辑搜索条件，在底部设置搜索精度和输出文件名称并查看进度。

基础模式适合按固定的天体层级设置条件；高级模式适合组合“任一满足”“至少满足 N 项”“取反”等逻辑，或设置星体之间的距离要求。两种模式的条件分别保存，切换模式不会自动转换条件，开始搜索时使用当前选择的模式。

### 基础模式
#### UI界面
在顶部选择“基础模式”，即可通过条件树编辑星区、恒星和星球条件。

![基础模式搜索界面](show_search_simple.png)

#### 搜索条件类型
戴森球计划的每个存档为一个星区，并按天体层次可分为星区-恒星-星球三级，或星区-恒星-行星-卫星四级。

类似的，本程序搜索条件分为星区、恒星、星球三类。其中星球可添加自身作为子条件，此时与四级天体相对应。三类条件支持的搜索内容及注意事项如下：

星区条件

- 14种矿脉最低数量
- 14种矿脉最低储量

恒星条件

- 恒星类型：可多选
- 最低光照
- 最远距离：输入0表示初始恒星系
- 符合数量：需要满足该条件的恒星系数量
- 14种矿脉最低数量：单极磁石仅在中子星和黑洞出现
- 14种矿脉最低储量

星球条件

- 星球类型：可多选，有且仅有初始星球为地中海类型
- 星球特点：即星球词条，可多选
- 液体类型
- 戴森球接收：全包（不使用透镜时全球可暖锅）、全接收（使用透镜时全球可暖锅）。一个恒星系最多只有一个全包星或两个全接收星
- 符合数量：需要满足该条件的行星数量
- 14种矿脉最低数量
- 14种矿脉最低储量

#### 搜索条件结构
在搜索种子时，搜索器会从星区条件开始，依次判定当前种子是否满足自身及其所有子条件。当有多个子条件时，搜索器会逐一对子条件进行判定，即子条件间相互独立，同一天体可满足多个子条件。并且需要所有子条件均满足时自身条件才被判定通过，即子条件间为“与”关系。

搜索器还允许直接将星球/行星条件作为星区条件的子条件，所有可能的条件结构如下所示：

```
星区条件
┣ 恒星条件
┃ ┣ 星球条件
┃ ┗ 行星条件
┃   ┗ 卫星条件
┣ 星球条件
┗ 行星条件
  ┗ 卫星条件
```

通过“管理”列的按钮或右键菜单添加、删除条件。星区条件是固定的根节点，不能删除；为星球添加卫星条件后，父条件用于筛选带有这些卫星的行星。

单击条件名称前的勾选框可选择是否启用当前条件的筛选字段，但不连锁至其子条件。取消星区条件的勾选只关闭星区矿物筛选，恒星、星球子条件仍会参与判定。

星区条件行可选择“保存有效种子”或“保存无效种子”。前者保存满足整套条件的种子，后者对整套条件的最终结果取反，保存不满足条件的种子；取反与星区矿物条件的勾选状态无关。

### 高级模式
#### UI界面
在顶部选择“高级模式”，即可通过逻辑组组织搜索条件。点击逻辑组“管理”列的加号或使用右键菜单，可添加逻辑组、恒星条件、行星条件、星区矿物条件或绑定条件。

![高级模式搜索界面](show_search_complex.png)

#### 逻辑组
高级模式以逻辑组作为根节点，按下列方式组合其直接子条件：

- 全部满足：所有子条件都通过。
- 任一满足：至少一个子条件通过。
- 至少满足 N 项：至少 N 个子条件通过，N 必须在 1 到子条件数量之间。
- 取反：必须且只能有一个子条件，该子条件不通过时，逻辑组才通过。

逻辑组可以嵌套。例如，要搜索“至少3颗蓝巨星”“至少2颗三卫星气巨”“至少6颗水世界”三项中满足至少两项的种子，可以建立一个“至少满足 N 项”的逻辑组，将 N 设为2，再分别添加这三项条件。

逻辑组不能为空；不符合结构要求时，界面会显示提示，需要修正后才能开始搜索。取消逻辑组的勾选后，该组整体视为通过，其内部条件不再参与判定。

#### 天体条件与星区矿物条件
恒星和行星条件的筛选字段与基础模式相同，恒星下仍可添加星球条件，星球下仍可添加卫星条件。逻辑组直接包含的行星条件在整个星区内筛选；恒星下的星球条件则只在对应恒星系内筛选。

“星区矿物条件”用于设置整个星区的14种矿脉最低数量和最低储量，可与其他条件一起放入逻辑组。取消该条件的勾选后，该项视为通过。使用“任一满足”或“至少满足 N 项”时，已取消勾选且视为通过的项目仍会计入通过项数。

#### 绑定条件
绑定条件用于判断当前种子是否存在足够数量、距离符合要求的星体配对。端点 A、端点 B 可分别选择恒星或行星条件，用于筛选两组星体；“最远距离”限制一对星体之间的距离，“绑定数量”设置至少需要多少对。

每个端点的“最大连接数”用于限制单个星体最多与多少个另一端星体形成配对。每对最多计一次，端点顺序不影响结果，同一对象可以匹配两端。对于行星条件，坐标使用所属恒星的位置进行近似。

例如，要寻找某类恒星附近的磁石星球，可将端点 A 设为对应的恒星条件，端点 B 设为具有单极磁石的行星条件，再设置最远距离、绑定数量及两端的最大连接数。

取消绑定条件的勾选后，该项整体视为通过。

### 两种模式的通用设置

#### 搜索结果保存
存储格式为.csv文件，可使用excel或wps进行查看。每行为一个种子，包括种子id和恒星数量，不包括资源倍率，与[DspFindSeed](https://github.com/Xinyuell/DspFindSeed)兼容。文件名称可在下方进行设置。保存位置为本程序根目录。

#### 范围搜索/二次搜索
范围搜索模式通过设置起始和中止的种子id、恒星数确定搜索范围。二次搜索模式通过导入之前保存的.csv种子列表确定搜索范围。二次搜索具有去重功能。

点击顶部的“范围搜索/二次搜索”切换，两种条件编辑模式都支持这两种搜索范围。

#### 标准模式/快速模式
标准模式下，会确保计算的矿脉数量/储量与游戏中尽可能一致，代表本程序的最高精度。但完整生成矿脉的性能开销较大，因此引入快速模式。在快速模式中，计算的矿脉数量/储量为理论最大值，实际矿脉数量平均为该值的78%，矿脉储量平均为该值的72%。快速模式对每个种子的性能开销基本一致，而标准模式差异较大。

点击底部的“标准模式/快速模式”切换搜索精度。基础模式和高级模式都支持这两种精度。

#### 按开局黑雾数量筛选（计划功能）

这项搜索条件尚未实现。计划按恒星系统计开局太空巢穴，按行星或卫星统计开局地面基地，并支持等于、至少和至多三种比较方式。地面基地按开局分配到该天体的中继站计数，每座基地对应一座中继站。可将星体条件放在恒星条件下，同时约束同一星系的巢穴数和指定天体的基地数。

## 种子查看教程
### UI界面
点击左侧眼睛符号，即可进入种子查看界面。该界面主要分为资源倍率选择、种子列表、天体信息展示、天体信息详情、种子排序五个部分。
![image](tutorial_check.png)

### 资源倍率选择
此设置影响查看器中种子信息生成和种子排序的资源倍率。

### 种子列表
查看器本身设计时并未考虑过大的种子量级，因此设置了10万个种子的上限。点击任意种子即可切换天体信息展示的内容。按住左键+拖拽可以多选种子进行批量删除或种子信息导出。Ctrl + A可以全选。

使用CPU完整获取一个种子信息视线程数不同大约需要1~3秒。启用GPU加速后一般<1秒。程序会缓存最近100个点击的种子信息。

除了种子id和恒星数外，还提供了排序值用来评估种子价值。在导出种子列表时，排序值会被一并导出。

### 天体信息展示&详情
点击天体信息展示中的任意天体即可查看该天体详情。注意当切换资源倍率后，界面不会自动刷新，需重新点击。

### 种子排序
查看器内置了矿脉数量、矿脉储量、行星类别、恒星类别四种常用的种子排序方式，同时可使用python代码进行自定义，具体教程可以参考[README.md](../README.md)。

第一个按钮可以切换升序/降序的排序方式。第二个按钮切换快速模式/标准模式。内置的四种排序模式进行了一定的性能优化。但自定义模式为了兼容性，未进行性能优化，排序时需要完整的生成每个种子的全部信息，CPU下速度较快速模式大约慢3000倍，请谨慎使用。

注意高产气巨在按照星球类别排序时会被视为气态巨星。

### 种子信息导出
在种子列表中单选或多选种子后，右键可选择导出种子信息。确定需要导出的内容后，点击下方导出按钮，选择导出文件夹。每个种子会生成一个**.csv**文件，因此在导出大量种子时，建议新建文件夹<s>（你也不想电脑桌面被文件淹没吧）</s>。
![image](tutorial_export_sample.png)

## 设置教程
### UI界面
点击左侧齿轮符号，即可进入设置界面。该界面分为基础设置和GPU设置两个部分。
![image](tutorial_setting.png)

### 基础设置
最大CPU线程数：控制搜索器和查看器最多同时创建的线程数。最高可设置为128线程，但实际调用的线程数不会超过CPU逻辑处理器数量。默认值与CPU逻辑处理器数量相同，注意此时在搜索和排序时UI界面可能会卡顿，若在意UI流畅性请将该值-1。

启用GPU加速：查看器在计算星球建造面积时需要生成星球地形，该过程极其耗时但可利用GPU加速计算。启用后，可显著降低查看器刷新种子信息时的延迟和自定义排序用时。本程序的GPU加速依赖OpenCL3.0和双精度浮点数计算，部分较老的GPU或核显可能不支持。

### GPU设置
工作组大小：该值对GPU加速的性能影响微乎其微，但不同GPU支持的最大值不同，在无法正常搜索/排序时请尝试减小该值。推荐保持256。

GPU设备：目前应用只支持调用最多一块GPU，推荐使用性能最高的GPU以提高性能。

最大GPU线程数：管理最多同时使用GPU加速的线程数，可以通过性能测试找到最优值。核显推荐4~8，独显性能差异较大，可选8~16。

GPU性能测试：测试在指定的CPU线程数下，不同GPU线程数对地形生成速度的影响，默认每个线程测试时间为1s，可酌情修改。

## 搜索器性能
目前搜索器已经不再使用GPU计算。性能表格如下，均为64星情况：

<table style="width:100%; border-collapse: collapse;">
  <tr class="table-header">
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">性能表格(seed/s)</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">级别1-快速</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">级别2-快速</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">级别3-快速</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">级别3-标准</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">级别4-标准</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">更好的出生点-标准</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">全珍奇硬飞-标准</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">全珍奇磁石-标准</th>
  </tr>
  <tr>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">CPU(Ultra 7 155H)</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">1793495</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">143695</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">101323</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">58349</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">289.81</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">416075</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">189537</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">151843</td>
  </tr>
</table>

- 级别1：以下四项至少满足三项：B型和O型蓝巨星合计至少3颗、O型蓝巨星至少2颗、至少20个恒星系没有初始太空巢穴、至少40个恒星系各自最多有1个初始太空巢穴。
- 级别2：以下三项至少满足两项：至少5颗水世界各自最多有5个初始地面基地、至少2颗气态巨星（含高产气巨）各有至少3颗卫星、B型和O型蓝巨星合计至少3颗。
- 级别3：星区内油井和单极磁石矿脉各至少250个。
- 级别4：星区内铁矿脉和铜矿脉各至少30000个。
- 更好的出生点：出生星系内的同一颗气态巨星、高产气巨或冰巨星，同时拥有一颗地中海卫星和一颗兼有刺笋结晶与可燃冰的贫瘠荒漠卫星。
- 全珍奇硬飞：星区内至少有100个单极磁石矿脉和400个刺笋结晶矿脉。距出生恒星8光年以内至少有一个O型恒星系，初始太空巢穴最多1个，第一颗行星为永昼永夜潮汐锁定，第二颗为全接收星。该星系还须有气态巨星（含高产气巨）、水、硫酸、油及除单极磁石外的全部珍奇资源。
- 全珍奇磁石：星区内至少有100个单极磁石矿脉。至少有一个O型恒星系没有初始太空巢穴，且有气态巨星（含高产气巨）、全接收星、水、硫酸、油及除单极磁石外的全部珍奇资源。距该星系12光年以内须有含单极磁石的星球。

## 查看器性能
查看器排序性能表格如下，均为64星情况。种子信息导出速度与自定义-标准模式近似：

<table style="width:100%; border-collapse: collapse;">
  <tr class="table-header">
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">性能表格(seed/s)</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">恒星类别</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">行星类别</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">矿物-快速模式</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">矿物-标准模式</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">自定义-快速模式</th>
    <th style="border: 1px solid #ddd; padding: 10px; text-align: center;">自定义-标准模式</th>
  </tr>
  <tr>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">CPU(Ultra 7 155H)</td>
    <td rowspan="3" style="border: 1px solid #ddd; padding: 10px; text-align: center; vertical-align: middle;">50377</td>
    <td rowspan="3" style="border: 1px solid #ddd; padding: 10px; text-align: center; vertical-align: middle;">52849</td>
    <td rowspan="3" style="border: 1px solid #ddd; padding: 10px; text-align: center; vertical-align: middle;">39387~47962</td>
    <td rowspan="3" style="border: 1px solid #ddd; padding: 10px; text-align: center; vertical-align: middle;">124.3~12306</td>
    <td rowspan="3" style="border: 1px solid #ddd; padding: 10px; text-align: center; vertical-align: middle;">6308</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">8.04</td>
  </tr>
  <tr class="zebra-row">
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">核显(Arc 128EU)</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">11.47</td>
  </tr>
  <tr>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">独显(RX 9070)</td>
    <td style="border: 1px solid #ddd; padding: 10px; text-align: center;">33.51</td>
  </tr>
</table>
