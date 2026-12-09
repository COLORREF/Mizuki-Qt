//
// Created by TX on 2026/6/25.
//

#ifndef MIZUKI_QT_RESOURCEPATH_H
#define MIZUKI_QT_RESOURCEPATH_H

#include <QString>
#include <QStringList>
#include <QUrl>

// ============================================================
// 资源路径统一声明
//
// 所有后端 URL、本地 qrc 资源路径均集中在此一处维护，
// 新增 / 修改资源路径只需改此文件，无需在业务代码中搜索硬编码字符串。
// ============================================================

namespace ResourcePath
{
    // ─────────────────────────────────────────────
    // 后端服务器相对路径（WASM 下浏览器自动解析 origin，Windows 下加 serverBase() 前缀）
    // ─────────────────────────────────────────────
    namespace Server
    {
        // 字体
        inline const QStringList Fonts = {
            QStringLiteral("font/Shirone/Yozai-Medium.ttf"),
            QStringLiteral("font/Shirone/Outfit-400.ttf"),
            QStringLiteral("font/Shirone/Outfit-500.ttf"),
            QStringLiteral("font/Shirone/Outfit-700.ttf"),
        };

        inline QString avatarUrl()
        {
            return QStringLiteral("Images/Profile/avatar.webp");
        }

        // 只读内容接口（v1），相对 serverBase() 解析
        inline QString apiHome() { return QStringLiteral("api/v1/home"); }

        inline QString apiPosts() { return QStringLiteral("api/v1/posts"); }

        inline QString apiCalendar() { return QStringLiteral("api/v1/calendar"); }
    }

    // ─────────────────────────────────────────────
    // 本地 Qt 资源（qrc 编译嵌入，通过 :/ 前缀访问）
    // ─────────────────────────────────────────────
    namespace Local
    {
        // 调色板 JSON 配置
        inline constexpr auto ColorProfile = ":/Profiles/Palette/ColorProfile.json";
    }

    // ─────────────────────────────────────────────
    // 平台基地址
    // ─────────────────────────────────────────────
#ifdef Q_OS_WIN
    inline QString serverBase() { return QStringLiteral("http://localhost:8000/"); }
#else
    inline QString serverBase() { return QString(); }
#endif

    // 相对路径统一经 QUrl::resolved 拼接：避免手工字符串拼接漏掉斜杠
    inline QUrl resolveServerUrl(const QString &path)
    {
        return QUrl(serverBase()).resolved(QUrl(path));
    }
} // namespace ResourcePath

#endif //MIZUKI_QT_RESOURCEPATH_H
