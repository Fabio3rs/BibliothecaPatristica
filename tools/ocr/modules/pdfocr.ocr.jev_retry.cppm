export module pdfocr.ocr.jev_retry;

import std;
import cpprequests;

namespace pdfocr::ocr::jev {
using namespace std::chrono_literals;

export bool stop_batch(std::string_view error, std::int64_t consecutive,
                       int jobs) {
    return error == "invalid_key" || error == "http_401" ||
           error == "http_402" || error == "http_403" || error == "http_404" ||
           error == "transport_tls" || error == "retry_after_too_long" ||
           consecutive >= std::max<std::int64_t>(10, 2LL * jobs);
}

export void run_workers(int jobs, std::int64_t limit,
                        const std::function<void()> &worker) {
    std::vector<std::jthread> threads;
    for (int i = 0; i < jobs && i < limit; ++i) {
        threads.emplace_back(worker);
    }
}

export bool retryable_status(int status) {
    return status == 408 || status == 409 || status == 429 ||
           (status >= 500 && status < 600);
}

export std::chrono::seconds retry_delay(const HttpResponse &response,
                                        int retry) {
    if (auto delay = response.retryAfter()) {
        // O SDK trunca frações de segundo ao converter datas HTTP.
        if (response.header("Retry-After")->contains(',')) {
            return *delay + 1s;
        }
        return *delay;
    }
    return 1s * (1 << std::clamp(retry, 0, 5));
}

std::string transport_code(const CurlError &e) {
    using Category = TransportErrorCategory;
    switch (e.category()) {
    case Category::Dns:
        return "transport_dns";
    case Category::Connection:
        return "transport_connection";
    case Category::Timeout:
        return "transport_timeout";
    case Category::ReadWrite:
        return "transport_io";
    case Category::Tls:
        return "transport_tls";
    case Category::Cancelled:
        return "transport_cancelled";
    case Category::Protocol:
        return "transport_protocol";
    default:
        return std::format("transport_curl_{}", static_cast<int>(e.code()));
    }
}

// Compartilhado pelos workers de uma execução, fora do mutex do SQLite.
export class RetryPolicy {
    using Clock = std::chrono::steady_clock;
    int retries;
    std::mutex mutex;
    Clock::time_point resume{};

    void wait() {
        std::unique_lock lock(mutex);
        while (Clock::now() < resume) {
            const auto until = resume;
            lock.unlock();
            std::this_thread::sleep_until(until);
            lock.lock();
        }
    }

  public:
    explicit RetryPolicy(int max_retries = 2) : retries(max_retries) {}

    HttpResponse request(const std::function<HttpResponse()> &send) {
        for (int attempt = 0;; ++attempt) {
            wait();
            HttpResponse response;
            std::string error;
            try {
                response = send();
            } catch (const CurlError &e) {
                error = transport_code(e);
                if (error == "transport_tls" ||
                    error == "transport_cancelled" ||
                    error == "transport_protocol") {
                    throw std::runtime_error(error);
                }
                if (e.httpStatus() >= 400) {
                    response.status = e.httpStatus();
                    response.headers = e.headers();
                    response.text = e.errorBody();
                }
            } catch (const std::exception &) {
                throw std::runtime_error("transport");
            }
            if (response.status != 0) {
                if (!retryable_status(response.status)) {
                    return response;
                }
                error = std::format("http_{}", response.status);
            } else if (error.empty()) {
                error = "transport";
            }
            const auto delay = retry_delay(response, attempt);
            const bool shared =
                response.status == 429 || response.retryAfter().has_value();
            if (shared) {
                if (delay > 300s) {
                    throw std::runtime_error("retry_after_too_long");
                }
                std::lock_guard lock(mutex);
                resume = std::max(resume, Clock::now() + delay);
            }
            if (attempt >= retries) {
                if (response.status == 0) {
                    throw std::runtime_error(error);
                }
                return response;
            }
            thread_local std::mt19937 rng{std::random_device{}()};
            const auto jitter = std::chrono::milliseconds(
                std::uniform_int_distribution<int>(0, 250)(rng));
            std::osyncstream(std::cerr)
                << "JEV " << error << " retry " << attempt + 1 << "/" << retries
                << " em " << (delay + jitter).count() << " ms\n";
            std::this_thread::sleep_for(delay + jitter);
        }
    }
};
} // namespace pdfocr::ocr::jev
