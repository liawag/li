# li 官网

简体中文 | [English](README.md)

li 的官方文档网站，使用 Next.js 静态导出构建。它从仓库内成对的 Markdown 文件渲染首页、完整文档集、搜索、浅色/深色主题以及英文/中文路由。

## 环境要求

- Node.js 20.9 或更高版本
- pnpm

## 本地运行

```sh
cd website
pnpm install
pnpm dev
```

开发服务器监听 `http://localhost:3000`。默认语言为英文，中文路由以 `/zh/` 开头。

## 构建

```sh
pnpm build
```

静态站点输出到 `website/out/`。可用任意静态服务器预览，例如：

```sh
python3 -m http.server 4173 --bind 127.0.0.1 -d out
```

## 路由

| 路由 | 内容 |
|---|---|
| `/` | 英文首页（默认） |
| `/zh/` | 中文首页 |
| `/docs/` | 英文文档总览 |
| `/docs/<slug>/` | 英文文档页 |
| `/zh/docs/` | 中文文档总览 |
| `/zh/docs/<slug>/` | 中文文档页 |

## 文档来源与导航

- 页面定义与侧边栏分组位于 `lib/nav.ts`；新增页面需要把成对的源文件加入仓库，并在此处增加一条记录。
- `lib/docs.ts` 从仓库根目录读取成对的 Markdown 文件，去掉语言切换行，提取标题、描述与目录，将相对 Markdown 链接改写为站内路由或 GitHub blob 链接，再通过 `remark`/`rehype` 渲染。
- 文档内容来自 `docs/`、`CONTRIBUTING.md`/`CONTRIBUTING.zh-CN.md`、`CHANGELOG.md`/`CHANGELOG.zh-CN.md`、`SECURITY.md`/`SECURITY.zh-CN.md` 与 `SUPPORT.md`/`SUPPORT.zh-CN.md`。两种语言由同一份页面定义渲染，因此页面不会只在单一语言出现。
- 顶部语言切换保留当前页面，在 `/docs/.../` 与 `/zh/docs/.../` 之间切换。

## 界面功能

- 默认英文并提供完整中文翻译；语言切换保留当前路由。
- 浅色与深色主题在首次访问时跟随系统设置，并将用户选择保存在 `localStorage`。
- 搜索索引覆盖页面标题、分组、章节与描述，支持 `Ctrl+K` / `Cmd+K` 快捷键。
- 文档布局包含可折叠分组导航、带滚动定位的右侧目录、上一篇/下一篇、GitHub 编辑链接与代码块复制按钮。
- 适配桌面、平板与移动端，小屏幕使用抽屉式导航。

## 校验

```sh
pnpm build
pnpm verify
pnpm typecheck
```

`pnpm verify` 检查 `out/`：任一页面缺少 `<html lang>` 属性或主题引导脚本、站内链接指向不存在的路由、残留未改写的 Markdown 链接，或者英文与中文文档路由未成对，都会报错。

除文档检查外，仓库 CI 还会在本目录执行 `pnpm install --frozen-lockfile`、`pnpm build` 与 `pnpm verify`。

## 部署

`.github/workflows/pages.yml` 工作流会以 Pages 的基础路径设置 `NEXT_PUBLIC_BASE_PATH` 构建站点，并将 `website/out/` 发布到 GitHub Pages：<https://liawag.github.io/li/>。本地按子路径构建时设置同一变量：

```sh
NEXT_PUBLIC_BASE_PATH=/li pnpm build
NEXT_PUBLIC_BASE_PATH=/li pnpm verify
```
