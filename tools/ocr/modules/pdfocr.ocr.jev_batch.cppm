export module pdfocr.ocr.jev_batch;

import std;
import pdfocr.ocr.jev;
import pdfocr.ocr.jev_storage;

namespace pdfocr::ocr::jev {
export struct Batch {
    std::int64_t limit;
    int jobs;
    std::string run;
    std::optional<std::int64_t> line_id;
    bool preview;
    bool by_id = false;
};

// Uma fila por processo. O mutex protege o cursor e a conexão, nunca a rede.
export bool
run_batch(Store &db, const Batch &options,
          std::function<Assessment(const PreparedImage &)> send,
          std::function<void(const Line &, const std::optional<Assessment> &,
                             std::string_view)>
              report) {
    const auto ranked =
        options.line_id || options.by_id ? std::nullopt : db.rank_pending();
    std::size_t index = 0;
    std::mutex mutex;
    std::int64_t cursor = 0, remaining = options.limit;
    std::exception_ptr failure;
    bool ok = true;
    std::int64_t consecutive_failures = 0;
    auto next = [&]() -> std::optional<Line> {
        std::lock_guard lock(mutex);
        if (remaining <= 0 || failure) {
            return {};
        }
        if (options.line_id) {
            remaining = 0;
            auto line = db.read_line(*options.line_id);
            if (!line) {
                throw std::runtime_error("line_not_found");
            }
            return line;
        }
        if (ranked) {
            while (index < ranked->size()) {
                const auto &candidate = (*ranked)[index++];
                auto line = db.read_pending(candidate.id, true);
                if (line) {
                    line->votes = candidate.votes;
                    --remaining;
                    return line;
                }
            }
            return {};
        }
        auto line = db.read_pending(cursor);
        if (line) {
            cursor = line->id;
            --remaining;
        }
        return line;
    };
    if (options.preview) {
        while (auto line = next()) {
            report(*line, std::nullopt, {});
        }
        return true;
    }
    auto worker = [&] {
        try {
            while (auto line = next()) {
                std::optional<Assessment> result;
                std::string error;
                PreparedImage prepared;
                try {
                    prepared = prepare_image(line->image);
                    result = send(prepared);
                } catch (const std::runtime_error &e) {
                    error = e.what();
                }
                std::lock_guard lock(mutex);
                db.audit(*line, options.run, result, error, prepared);
                if (result) {
                    consecutive_failures = 0;
                } else {
                    ok = false;
                    if (error != "unsupported_image" && error != "encoding") {
                        ++consecutive_failures;
                    }
                    if (remaining > 0 &&
                        stop_batch(error, consecutive_failures, options.jobs)) {
                        std::cerr
                            << "JEV: lote interrompido após "
                            << consecutive_failures
                            << " falha(s) consecutiva(s), última causa "
                            << error
                            << ". As linhas sem sucesso continuam pendentes.\n";
                        remaining = 0;
                    }
                }
                report(*line, result, error);
            }
        } catch (...) {
            std::lock_guard lock(mutex);
            if (!failure) {
                failure = std::current_exception();
            }
        }
    };
    run_workers(options.jobs, options.limit, worker);
    if (failure) {
        std::rethrow_exception(failure);
    }
    return ok;
}
} // namespace pdfocr::ocr::jev
