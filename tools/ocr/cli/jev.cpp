#!/usr/bin/env -S cxx_execute

#if 0
echo "This is a C++ program. Check the shebang." >&2
exit 126
#endif

import std;
import argparse;
import pdfocr.ocr.jev_cli;
import pdfocr.ocr.jev;
import pdfocr.ocr.jev_storage;
import cpprequests;
import sqlite3;
import pdfocr.ocr.jev_batch;

namespace jev = pdfocr::ocr::jev;

int from_db(const jev::Options &opts, jev::RetryPolicy &retry) {
    const auto path = opts.db->value_or("ocr.db");
    const bool payload = *opts.payload;
    const bool preview = *opts.dry_run;
    const auto id = opts.selected_id();
    const auto limit = opts.batch_limit();
    jev::Store db(sqlite3_open_v2(path, payload || preview
                                            ? SQLITE_OPEN_READONLY
                                            : SQLITE_OPEN_READWRITE));
    if (payload) {
        auto line = db.read_line(*id);
        if (!line) {
            throw std::runtime_error("line_not_found");
        }
        std::cout << jev::make_payload(line->image) << '\n';
        return 0;
    }
    if (!preview) {
        auto key = std::getenv("AI_GATEWAY_API_KEY");
        if (!key || !*key) {
            throw std::runtime_error("invalid_key");
        }
        db.initialize();
    }
    auto run = std::format(
        "jev-{}", std::chrono::system_clock::now().time_since_epoch().count());
    jev::Batch batch{.limit = limit,
                     .jobs = opts.jobs->value_or(4),
                     .run = run,
                     .line_id = id,
                     .preview = preview,
                     .by_id = *opts.order == "id"};
    auto report = [&](const jev::Line &line,
                      const std::optional<jev::Assessment> &result,
                      std::string_view error) {
        nlohmann::json out;
        if (result) {
            out = result->as_object();
        } else if (preview) {
            out["dry_run"] = true;
        } else {
            out["error"] = error;
        }
        out["line_id"] = line.id;
        if (line.votes) {
            out["model_count"] = line.votes->models;
            out["distinct_texts"] = line.votes->variants;
            out["top_votes"] = line.votes->strongest;
            if (line.votes->models >= 2) {
                out["disagreement"] =
                    1.0 - double(line.votes->strongest) / line.votes->models;
            } else {
                out["disagreement"] = nullptr;
            }
        }
        if (!preview) {
            out["run_id"] = run;
        }
        std::cout << out.dump() << std::endl;
    };
    auto send = [&](const jev::PreparedImage &image) {
        return jev::evaluate_prepared(image, retry, *opts.debug_response);
    };
    return jev::run_batch(db, batch, send, report) ? 0 : 1;
}

int main(int argc, char **argv) {
    const auto opts = argparse::parse_or_exit<jev::Options>(argc, argv);
    try {
        opts.validate();
        jev::RetryPolicy retry(opts.max_retries->value_or(2));
        if (opts.selected_id() || opts.pending) {
            return from_db(opts, retry);
        }
        if (*opts.init_db) {
            jev::Store(**opts.init_db).initialize();
            return 0;
        }
        std::size_t limit = opts.replay ? 1048576 : 16 * 1048576;
        std::string input;
        std::array<char, 16384> buf;
        while (std::cin.read(buf.data(), buf.size()) || std::cin.gcount()) {
            input.append(buf.data(), std::cin.gcount());
            if (input.size() > limit) {
                throw std::runtime_error("input_too_large");
            }
        }
        if (std::cin.bad()) {
            throw std::runtime_error("input_error");
        }
        if (opts.payload) {
            std::cout << jev::make_payload(input);
        } else if (opts.replay) {
            std::cout << jev::classify(input, true).json();
        } else if (*opts.store) {
            jev::Store db(**opts.store);
            jev::Attempt a{.line_id = **opts.id,
                           .run_id = **opts.run,
                           .mode = **opts.mode,
                           .prior_status = **opts.status,
                           .image_source = **opts.source};
            db.validate(a);
            std::optional<jev::Assessment> result;
            std::string error;
            jev::PreparedImage prepared;
            try {
                prepared = jev::prepare_image(input);
                result = jev::evaluate_prepared(prepared, retry);
            } catch (const std::runtime_error &e) {
                error = e.what();
            }
            const bool applied = db.record(a, input, result, error, prepared);
            std::cout << nlohmann::json{{"applied", applied}, {"error", error}}
                             .dump();
        } else {
            std::cout << jev::evaluate_prepared(jev::prepare_image(input),
                                                retry, *opts.debug_response)
                             .json();
        }
        std::cout << '\n';
    } catch (const std::invalid_argument &e) {
        std::cerr << e.what() << '\n';
        return 2;
    } catch (const std::runtime_error &e) {
        std::cerr << e.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "invalid_response\n";
        return 1;
    }
}
