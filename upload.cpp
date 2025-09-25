
// upload.cpp
// Kompilyatsiya: g++ upload.cpp -o upload -lcurl
// Ishlatish: ./upload /yo'l/film.mp4 "Video sarlavhasi" http://127.0.0.1:5000/upload

#include <curl/curl.h>
#include <iostream>
#include <string>
#include <filesystem>

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cerr << "Foydalanish: " << argv[0] << " <fayl_yoli> <sarlavha> <server_upload_url>\n";
        std::cerr << "Misol: " << argv[0] << " ./video.mp4 \"Mening video\" http://127.0.0.1:5000/upload\n";
        return 1;
    }

    std::string file_path = argv[1];
    std::string title = argv[2];
    std::string url = argv[3];

    try {
        if (!std::filesystem::exists(file_path)) {
            std::cerr << "Xato: fayl topilmadi: " << file_path << "\n";
            return 2;
        }
        if (!std::filesystem::is_regular_file(file_path)) {
            std::cerr << "Xato: berilgan yo'l oddiy fayl emas: " << file_path << "\n";
            return 3;
        }
    } catch (const std::exception &e) {
        std::cerr << "Filesystem xatosi: " << e.what() << "\n";
        return 4;
    }

    CURL *curl;
    CURLcode res;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();
    if (!curl) {
        std::cerr << "libcurl init qilishda xato\n";
        curl_global_cleanup();
        return 5;
    }

    struct curl_mime *mime = nullptr;
    struct curl_mimepart *part = nullptr;

    mime = curl_mime_init(curl);
    if (!mime) {
        std::cerr << "curl_mime_init xatosi\n";
        curl_easy_cleanup(curl);
        curl_global_cleanup();
        return 6;
    }

    part = curl_mime_addpart(mime);
    curl_mime_name(part, "video_file");
    curl_mime_filedata(part, file_path.c_str());

    part = curl_mime_addpart(mime);
    curl_mime_name(part, "title");
    curl_mime_data(part, title.c_str(), CURL_ZERO_TERMINATED);

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);

    std::string response;
    auto write_callback = [](char* ptr, size_t size, size_t nmemb, void* userdata) -> size_t {
        std::string* resp = static_cast<std::string*>(userdata);
        size_t total = size * nmemb;
        resp->append(ptr, total);
        return total;
    };
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

#if LIBCURL_VERSION_NUM >= 0x072000
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION,
        +[](void* clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow) -> int {
            (void)clientp;
            if (ultotal > 0) {
                double pct = (double)ulnow / (double)ultotal * 100.0;
                std::cout << "\rYuklanmoqda: " << ulnow << " / " << ultotal << " (" << (int)pct << "%)   " << std::flush;
            } else {
                std::cout << "\rYuklanmoqda: " << ulnow << " bayt     " << std::flush;
            }
            return 0;
        }
    );
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, nullptr);
#endif

    res = curl_easy_perform(curl);
    std::cout << std::endl;
    if (res != CURLE_OK) {
        std::cerr << "So'rov yuborishda xato: " << curl_easy_strerror(res) << " (" << res << ")\n";
        curl_mime_free(mime);
        curl_easy_cleanup(curl);
        curl_global_cleanup();
        return 7;
    }

    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    std::cout << "HTTP status: " << http_code << "\\n";
    if (!response.empty()) {
        std::cout << "Server javobi:\\n" << response << "\\n";
    }

    if (http_code >= 200 && http_code < 300) {
        std::cout << "Yuklash muvaffaqiyatli yakunlandi.\\n";
    } else {
        std::cerr << "Yuklash server tomonidan muvaffaqiyatsiz deb belgilanadi.\\n";
    }

    curl_mime_free(mime);
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    return (http_code >= 200 && http_code < 300) ? 0 : 8;
}
