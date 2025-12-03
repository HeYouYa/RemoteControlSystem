# Requirements Document

## Introduction

本文档定义了参数设置界面(SettingsPage)的重构需求。目标是将现有的布局混乱的设置界面重构为一个结构清晰、布局合理的现代化设置界面。

**设计约束：**
- 默认分辨率：1920x1080（不含30px状态栏，实际内容区1920x1050）
- 最小分辨率：1024x768
- 内容区尺寸：扣除导航栏(220px)和顶部栏(60px)后，默认内容区约1700x990
- 布局原则：一页显示完全，不使用滚动，内容占满可用空间
- 扩展性：支持添加新的子设置界面

## Glossary

- **SettingsPage**: 参数设置主界面，包含导航栏和内容区
- **GeneralSettings**: 通用设置界面，包含串口配置、路径设置、手柄设置
- **ManualSettings**: 手动模式设置界面，包含电机参数和油缸参数配置
- **SettingsCard**: 设置卡片组件，用于分组显示相关设置项
- **SettingsTable**: 设置表格组件，用于显示可编辑的参数列表
- **ViewModel**: 视图模型，提供数据绑定和业务逻辑

## Requirements

### Requirement 1: 主框架布局

**User Story:** As a 用户, I want 参数设置界面有清晰的导航结构, so that 我能快速找到需要修改的设置项。

#### Acceptance Criteria

1. THE SettingsPage SHALL display a left navigation panel with fixed width of 220 pixels
2. THE SettingsPage SHALL display a content area that fills the remaining horizontal space (default 1700px at 1920 width)
3. THE SettingsPage SHALL display a top header bar with height of 60 pixels containing title and back button
4. WHEN a navigation item is clicked, THE SettingsPage SHALL switch to the corresponding settings panel using StackLayout
5. THE SettingsPage SHALL support adding new navigation items through a ListModel without code modification

### Requirement 2: 通用设置界面布局

**User Story:** As a 用户, I want 通用设置界面的各个设置区域清晰分组且一页显示完全, so that 我能直观地理解和修改各项配置。

#### Acceptance Criteria

1. THE GeneralSettings SHALL use a single-column layout with top row containing serial and path settings side by side (50%/50%)
2. THE GeneralSettings SHALL display all content without scrolling at 1920x1080 resolution
3. THE GeneralSettings SHALL fill the entire available content area height (approximately 990px)
4. THE GeneralSettings SHALL display serial port settings card (140px height) with 5 configuration fields in 3-row layout (port+refresh, baudrate+databits, stopbits+parity)
5. THE GeneralSettings SHALL display path settings card (140px height) with 3 path fields (model, recording, config) and browse buttons
6. THE GeneralSettings SHALL display joystick settings card that fills remaining height with status bar, parameters section, left/right joystick tab selector, and button mapping table for selected joystick
7. THE GeneralSettings SHALL display action buttons (reset, apply, save) in a fixed footer row (50px height)

### Requirement 3: 手动模式设置界面布局

**User Story:** As a 用户, I want 手动模式设置界面能清晰展示电机和油缸参数表格且一页显示完全, so that 我能方便地查看和编辑设备参数。

#### Acceptance Criteria

1. THE ManualSettings SHALL use a two-row layout: top section (55% height) for motor table, bottom section (45% height) for cylinder table
2. THE ManualSettings SHALL display table headers without scrolling, with data rows supporting internal scrolling when content exceeds visible area
3. THE ManualSettings SHALL fill the entire available content area (approximately 1700x990)
4. THE ManualSettings SHALL display motor parameters table with proportional column widths that adapt to container width
5. THE ManualSettings SHALL display cylinder parameters table with proportional column widths that adapt to container width
6. THE ManualSettings SHALL provide add and delete buttons in each table title bar
7. THE ManualSettings SHALL display action buttons (save, apply, reset) in a fixed footer row with height of 50 pixels
8. WHEN motor or cylinder count exceeds visible rows, THE table data area SHALL enable vertical scrolling while keeping header fixed

### Requirement 4: 自适应布局

**User Story:** As a 用户, I want 设置界面能适应窗口大小变化, so that 我在调整窗口时界面仍然可用。

#### Acceptance Criteria

1. WHEN window is resized, THE content area SHALL proportionally adjust all child elements
2. THE table columns SHALL use percentage-based widths to maintain proportions during resize
3. THE card sections SHALL maintain their relative proportions (40%/60% for GeneralSettings, 55%/45% for ManualSettings)
4. WHEN content exceeds minimum displayable size, THE tables SHALL enable internal scrolling only for data rows
5. THE minimum content width SHALL be 800 pixels to ensure all controls remain usable

### Requirement 5: 组件化设计

**User Story:** As a 开发者, I want 设置界面使用可复用的组件, so that 代码易于维护和扩展新的设置界面。

#### Acceptance Criteria

1. THE SettingsPage SHALL use a reusable SettingsCard component with title, icon, and content slot
2. THE SettingsPage SHALL use a reusable SettingsTable component with configurable columns and editable cells
3. THE SettingsPage SHALL use a reusable FormField component for label-input pairs with consistent styling
4. THE SettingsPage SHALL use a reusable ActionButton component for save, apply, reset, add, delete buttons
5. WHEN a new settings panel is added, THE developer SHALL create a new QML file and add one entry to navigationModel

### Requirement 6: 状态管理

**User Story:** As a 用户, I want 设置界面能正确追踪未保存的更改, so that 我不会意外丢失修改。

#### Acceptance Criteria

1. WHEN any setting value is modified, THE SettingsPage SHALL set hasUnsavedChanges to true
2. THE save button SHALL change color from gray (#6c757d) to green (#28a745) when hasUnsavedChanges is true
3. WHEN settings are saved successfully, THE SettingsPage SHALL set hasUnsavedChanges to false
4. THE reset button SHALL restore all settings to their last saved values and set hasUnsavedChanges to false
5. WHEN the user clicks back with unsaved changes, THE SettingsPage SHALL emit backRequested signal (confirmation handled by parent)

### Requirement 7: 视觉规范

**User Story:** As a 用户, I want 设置界面有统一的视觉风格, so that 界面看起来专业且易于使用。

#### Acceptance Criteria

1. THE SettingsPage SHALL use color scheme: navigation background #3d566e, content background #ecf0f1, card background white, primary accent #3498db
2. THE SettingsPage SHALL use font sizes: section title 14px bold, label 12px, input 11px, table header 11px bold
3. THE SettingsPage SHALL use spacing: card margin 12px, card padding 12px, element gap 8px, table row height 32px
4. THE SettingsPage SHALL use border radius: card 6px, input 3px, button 4px
5. THE SettingsPage SHALL use consistent button colors: primary #3498db, success #28a745, danger #dc3545, secondary #6c757d
