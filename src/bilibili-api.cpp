#include "bilibili-api.h"

#include <obs-module.h>

// appsign 协议强制要求 MD5，无法替换为更安全的算法。
// 明确已知情 MD5 的密码学缺陷，此处抑制 OpenSSL 3.0 起的弃用警告。
#define OPENSSL_SUPPRESS_DEPRECATED

#include <regex>
#include <sstream>
#include <iomanip>
#include <openssl/md5.h>

// ── static constants ──

#define BILI_USER_AGENT "Mozilla/5.0 (Windows NT 10.0; Win64; x64)" \
    " AppleWebKit/537.36 (KHTML, like Gecko)" \
    " Chrome/120.0.0.0 Safari/537.36"

const std::string BilibiliApi::APP_KEY = "aae92bc66f3edfab";
const std::string BilibiliApi::APP_SEC = "af125a0d5279fd576c1b4418a3e8276d";

// ── helpers ──

static std::string json_value_raw(const json &v)
{
    if (v.is_string())
        return v.get<std::string>();
    return v.dump();
}

static std::string md5_hex(const std::string &in)
{
    unsigned char hash[MD5_DIGEST_LENGTH];
    MD5(reinterpret_cast<const unsigned char *>(in.data()), in.size(), hash);
    std::ostringstream out;
    for (auto c : hash)
        out << std::hex << std::setw(2) << std::setfill('0') << (int)c;
    return out.str();
}

static std::string url_encode(const std::string &s)
{
    std::ostringstream out;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            out << c;
        else
            out << '%' << std::hex << std::setw(2) << std::setfill('0') << (int)c;
    }
    return out.str();
}

// ── constructor / destructor ──

BilibiliApi::BilibiliApi() = default;
BilibiliApi::~BilibiliApi() = default;

void BilibiliApi::update_cookies(const std::unordered_map<std::string, std::string> &cookies)
{
    std::lock_guard<std::mutex> lock(api_mutex_);
    cookie_str_.clear();
    for (auto &[k, v] : cookies) {
        if (!cookie_str_.empty()) cookie_str_ += "; ";
        cookie_str_ += k + "=" + v;
        if (k == "bili_jct") csrf_ = v;
    }
}

// ── curl callbacks ──

size_t BilibiliApi::write_cb(void *ptr, size_t size, size_t nmemb, void *userdata)
{
    auto *str = static_cast<std::string *>(userdata);
    str->append(static_cast<char *>(ptr), size * nmemb);
    return size * nmemb;
}

size_t BilibiliApi::header_cb(void *ptr, size_t size, size_t nmemb, void *userdata)
{
    auto *cookies = static_cast<std::unordered_map<std::string, std::string> *>(userdata);
    std::string header(static_cast<char *>(ptr), size * nmemb);
    static const std::regex set_cookie_re("^set-cookie:\\s*([^=]+)=([^;]+)", std::regex_constants::icase);
    std::smatch m;
    if (std::regex_search(header, m, set_cookie_re)) {
        (*cookies)[m[1]] = m[2];
    }
    return size * nmemb;
}

// ── request core ──

std::string BilibiliApi::build_query(const json &params) const
{
    if (params.is_null()) return "";
    std::string qs;
    for (auto it = params.begin(); it != params.end(); ++it) {
        if (!qs.empty()) qs += "&";
        qs += url_encode(it.key()) + "=" + url_encode(json_value_raw(it.value()));
    }
    return qs;
}

json BilibiliApi::appsign(json params) const
{
    params["appkey"] = APP_KEY;
    std::string qs = build_query(params);
    params["sign"] = md5_hex(qs + APP_SEC);
    return params;
}


ApiResult BilibiliApi::do_request(const std::string &method, const std::string &url,
                                   const json &params, const json &data)
{
    std::string cookie_str;
    {
        std::lock_guard<std::mutex> lock(api_mutex_);
        cookie_str = cookie_str_;
    }

    ApiResult res;
    CURL *curl = curl_easy_init();
    if (!curl) {
        res.msg = "curl initialization failed";
        return res;
    }

    std::string response_body;
    std::string postdata;
    std::unordered_map<std::string, std::string> resp_cookies;

    // Build URL with params
    std::string full_url = url;
    if (!params.is_null()) {
        full_url += "?" + build_query(params);
    }

    curl_easy_setopt(curl, CURLOPT_URL, full_url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &resp_cookies);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    // Headers
    struct curl_slist *headers = nullptr;
    headers = curl_slist_append(headers, "accept: application/json, text/plain, */*");
    headers = curl_slist_append(headers, "accept-language: zh-CN,zh;q=0.9");
    headers = curl_slist_append(headers, "user-agent: " BILI_USER_AGENT);
    headers = curl_slist_append(headers, "origin: https://www.bilibili.com");
    headers = curl_slist_append(headers, "referer: https://www.bilibili.com/");

    if (method == "POST") {
        if (!data.is_null()) {
            postdata = build_query(data);
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, postdata.c_str());
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)postdata.size());
        } else {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
        }
        headers = curl_slist_append(headers, "content-type: application/x-www-form-urlencoded; charset=UTF-8");
    } else {
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    }

    // Cookies
    if (!cookie_str.empty()) {
        curl_easy_setopt(curl, CURLOPT_COOKIE, cookie_str.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    CURLcode cc = curl_easy_perform(curl);
    curl_slist_free_all(headers);

    if (cc != CURLE_OK) {
        curl_easy_cleanup(curl);
        res.code = -1;
        res.msg = curl_easy_strerror(cc);
        return res;
    }

    curl_easy_cleanup(curl);

    try {
        auto j = json::parse(response_body);
        res.ok = true;
        res.data = j;
        res.code = j.value("code", -1);
        res.msg = j.value("msg", j.value("message", ""));
        res.response_cookies = resp_cookies;
    } catch (...) {
        res.msg = "JSON decode error";
    }

    return res;
}

ApiResult BilibiliApi::do_get(const std::string &url, const json &params)
{
    return do_request("GET", url, params, nullptr);
}

ApiResult BilibiliApi::do_post(const std::string &url, const json &data, const json &params)
{
    return do_request("POST", url, params, data);
}

// ── API methods ──

ApiResult BilibiliApi::get_passport_qrcode()
{
    return do_get("https://passport.bilibili.com/x/passport-login/web/qrcode/generate");
}

ApiResult BilibiliApi::poll_passport_qrcode(const std::string &qrcode_key)
{
    // Need a separate call that also returns cookies
    CURL *curl = curl_easy_init();
    std::string body;
    std::unordered_map<std::string, std::string> resp_cookies;

    std::string url = "https://passport.bilibili.com/x/passport-login/web/qrcode/poll?qrcode_key=" + url_encode(qrcode_key);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &resp_cookies);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    struct curl_slist *h = nullptr;
    h = curl_slist_append(h, "user-agent: " BILI_USER_AGENT);
    h = curl_slist_append(h, "referer: https://www.bilibili.com/");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, h);

    ApiResult res;
    CURLcode cc = curl_easy_perform(curl);
    curl_slist_free_all(h);
    curl_easy_cleanup(curl);

    if (cc != CURLE_OK) {
        res.msg = curl_easy_strerror(cc);
        return res;
    }

    try {
        auto j = json::parse(body);
        res.ok = true;
        res.data = j;
        res.response_cookies = resp_cookies;
    } catch (...) {
        res.msg = "JSON decode error";
    }
    return res;
}

ApiResult BilibiliApi::get_user_info()
{
    return do_get("https://api.bilibili.com/x/web-interface/nav");
}

ApiResult BilibiliApi::get_user_stat()
{
    return do_get("https://api.bilibili.com/x/web-interface/nav/stat");
}

ApiResult BilibiliApi::get_room_id_by_uid(const std::string &uid)
{
    return do_get("https://api.live.bilibili.com/room/v2/Room/room_id_by_uid",
                   json{{"uid", uid}});
}

ApiResult BilibiliApi::get_room_info(const std::string &room_id)
{
    return do_get("https://api.live.bilibili.com/room/v1/Room/get_info",
                   json{{"room_id", room_id}});
}

ApiResult BilibiliApi::get_area_list()
{
    return do_get("https://api.live.bilibili.com/room/v1/Area/getList",
                   json{{"show_pinyin", 1}});
}

ApiResult BilibiliApi::update_title(const std::string &room_id, const std::string &title)
{
    std::string csrf;
    {
        std::lock_guard<std::mutex> lock(api_mutex_);
        csrf = csrf_;
    }
    return do_post("https://api.live.bilibili.com/room/v1/Room/update",
                    json{{"room_id", room_id}, {"platform", "pc_link"},
                          {"title", title}, {"csrf_token", csrf}, {"csrf", csrf}});
}

ApiResult BilibiliApi::update_area(const std::string &room_id, const std::string &area_id)
{
    std::string csrf;
    {
        std::lock_guard<std::mutex> lock(api_mutex_);
        csrf = csrf_;
    }
    return do_post("https://api.live.bilibili.com/room/v1/Room/update",
                    json{{"room_id", room_id}, {"area_id", area_id},
                          {"platform", "pc_link"},
                          {"csrf_token", csrf}, {"csrf", csrf}});
}

ApiResult BilibiliApi::start_live(const std::string &room_id, const std::string &area_id)
{
    blog(LOG_INFO, "[bilibili-live-obs] start_live room=%s area=%s",
         room_id.c_str(), area_id.c_str());

    auto ts_res = do_get("https://api.bilibili.com/x/report/click/now");
    if (!ts_res.ok || ts_res.code != 0) {
        blog(LOG_WARNING, "[bilibili-live-obs] start_live: get_time failed code=%d msg=%s",
             ts_res.code, ts_res.msg.c_str());
        return ts_res;
    }

    std::string ts = json_value_raw(ts_res.data["data"]["now"]);

    auto v_params = appsign(json{{"system_version", 2}, {"ts", ts}});
    auto v_res = do_get("https://api.live.bilibili.com/xlive/app-blink/v1/liveVersionInfo/getHomePageLiveVersion",
                         v_params);
    if (!v_res.ok || v_res.code != 0) {
        blog(LOG_WARNING, "[bilibili-live-obs] start_live: get_version failed code=%d msg=%s",
             v_res.code, v_res.msg.c_str());
        return v_res;
    }

    std::string csrf;
    {
        std::lock_guard<std::mutex> lock(api_mutex_);
        csrf = csrf_;
    }

    json post_data = appsign(json{
        {"room_id", room_id}, {"platform", "pc_link"},
        {"area_v2", area_id}, {"backup_stream", "0"},
        {"csrf_token", csrf}, {"csrf", csrf},
        {"build", v_res.data["data"]["build"]},
        {"version", v_res.data["data"]["curr_version"]},
        {"ts", ts}
    });
    auto result = do_post("https://api.live.bilibili.com/room/v1/Room/startLive", post_data);
    blog(LOG_INFO, "[bilibili-live-obs] start_live result: ok=%d code=%d msg=%s",
         result.ok, result.code, result.msg.c_str());
    return result;
}

ApiResult BilibiliApi::stop_live(const std::string &room_id)
{
    std::string csrf;
    {
        std::lock_guard<std::mutex> lock(api_mutex_);
        csrf = csrf_;
    }
    return do_post("https://api.live.bilibili.com/room/v1/Room/stopLive",
                    json{{"room_id", room_id}, {"platform", "pc_link"},
                          {"csrf_token", csrf}, {"csrf", csrf}});
}

ApiResult BilibiliApi::logout_session()
{
    // passport 注销接口：携带 cookie（SESSDATA）+ biliCSRF，使会话服务端失效
    std::string csrf;
    {
        std::lock_guard<std::mutex> lock(api_mutex_);
        csrf = csrf_;
    }
    json data = {{"biliCSRF", csrf}};
    return do_post("https://passport.bilibili.com/login/exit/v2", data);
}
