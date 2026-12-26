// src/App/VariablesApi.hpp — 采集变量维护专用端点 (方案 B 前后端分权)
// 现场使用者只维护 tags 数组 (采集点位); devices / resilience / webApi 等工程态字段
// 由 ConfigStore 整文件写保护 (WebApiServer::SetVariablesOnlyMode) 兜底, 无法被就地篡改。
//   GET  /api/variables   -> 200 {"devices":[...], "tags":[...]} (只读工程态设备 + 当前变量)
//   PUT  /api/variables   -> body {"tags":[...]}; 仅替换 tags.json 的 tags 数组,
//                            保留其余字段, 经 ConfigStore::Save 走完整校验/备份/原子写/热重载
#ifndef MYPROT_APP_VARIABLESAPI_HPP
#define MYPROT_APP_VARIABLESAPI_HPP

#include <utility>
#include <string>

#include "AppContext.hpp"

namespace MyProt { namespace App {

/// /api/variables HTTP 适配; 返回 (HTTP status, JSON body)
std::pair<int, std::string> HandleVariablesApi(
    const AppContext& ctx, const HttpRequest& req);

}} // namespace MyProt::App

#endif // MYPROT_APP_VARIABLESAPI_HPP
