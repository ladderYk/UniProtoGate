// src/App/VariablesApi.cpp — 采集变量维护专用端点 (方案 B 前后端分权)
// 设计要点:
//   - tags.json 是单文件, 同时承载 devices / resilience / webApi / tags 四块;
//     因此不能只按 ConfigScope 拦截, 而由本端点读取现文件、仅替换 tags 数组后
//     交给 ConfigStore::Save 走完整校验→备份→原子写→热重载链路。
//   - 工程态字段 (devices/resilience/webApi/schemaVersion) 原样保留, 现场使用者
//     无论怎么调用 API 都碰不到它们; 配合 WebApiServer::SetVariablesOnlyMode
//     锁死整文件写, 构成前后端分权。

#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "MyProt/Service/ConfigStore.hpp"
#include "VariablesApi.hpp"

namespace MyProt { namespace App {

namespace {

std::string JsonError(const std::string& msg) {
    nlohmann::json j;
    j["error"] = msg;
    return j.dump();
}

} // namespace

std::pair<int, std::string> HandleVariablesApi(
        const AppContext& ctx, const HttpRequest& req) {
    typedef std::pair<int, std::string> Resp;
    const std::string& path = req.path;
    const std::string& method = req.method;

    // 路径严格匹配 /api/variables (允许带 query), 不接受子路径
    const std::string pathOnly = path.substr(0, path.find('?'));
    if (pathOnly != "/api/variables")
        return Resp(404, JsonError("unknown variables endpoint"));

    const Service::ConfigScope scope = Service::ConfigScope::Tags;
    const std::string name = "tags";  // ConfigStore 对 Tags scope 忽略 name, 固定指向 tags.json

    // ── GET: 下发只读设备清单 + 当前采集变量 ──
    if (method == "GET") {
        auto cur = ctx.store->Get(scope, name);
        if (!cur.has_value())
            return Resp(500, JsonError("读取 tags.json 失败: " + cur.error().message));
        try {
            nlohmann::json doc = nlohmann::json::parse(cur.value());
            nlohmann::json out;
            out["devices"] = doc.value("devices", nlohmann::json::array());
            out["tags"] = doc.value("tags", nlohmann::json::array());
            return Resp(200, out.dump());
        } catch (const std::exception& e) {
            return Resp(500, JsonError("tags.json 解析失败: " + std::string(e.what())));
        }
    }

    // ── PUT: 仅替换 tags 数组 ──
    if (method != "PUT")
        return Resp(405, JsonError("method not allowed; use GET or PUT /api/variables"));

    nlohmann::json body;
    try {
        body = nlohmann::json::parse(req.body);
    } catch (const std::exception&) {
        return Resp(400, JsonError("JSON 解析失败, body 须为 {\"tags\":[...]}"));
    }
    nlohmann::json::const_iterator jt = body.find("tags");
    if (!body.is_object() || jt == body.end() || !jt->is_array()) {
        return Resp(400, JsonError("body 须为 {\"tags\":[...]}, tags 必须是数组"));
    }

    // 读取磁盘现文件, 只覆写 tags 键, 其余字段原样保留
    auto cur = ctx.store->Get(scope, name);
    if (!cur.has_value())
        return Resp(500, JsonError("读取 tags.json 失败: " + cur.error().message));
    nlohmann::json merged;
    try {
        merged = nlohmann::json::parse(cur.value());
    } catch (const std::exception& e) {
        return Resp(500, JsonError("tags.json 解析失败: " + std::string(e.what())));
    }
    if (!merged.is_object())
        return Resp(500, JsonError("tags.json 顶层必须是对象"));

    const std::size_t count = jt->size();
    merged["tags"] = *jt;

    // 复用 ConfigStore 的校验→备份→原子写→热重载 (失败自动回滚)
    auto saved = ctx.store->Save(scope, name, merged.dump(2));
    if (!saved.has_value())
        return Resp(400, JsonError(saved.error().message));

    nlohmann::json ok;
    ok["ok"] = true;
    ok["count"] = count;
    return Resp(200, ok.dump());
}

}} // namespace MyProt::App
