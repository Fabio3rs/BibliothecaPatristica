export module pdfocr.ocr.jev_cli;

import std;
import argparse;

export namespace pdfocr::ocr::jev {
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Avalia recortes de OCR com o JEV e registra "
                       "probabilidades no SQLite.",
        .examples = "./tools/ocr/cli/jev.cpp --payload --line-id 39980\n"
                    "./tools/ocr/cli/jev.cpp --evaluate --pending --limit 20 --dry-run\n"
                    "./tools/ocr/cli/jev.cpp --evaluate --pending --limit 20 --jobs 4\n"
                    "./tools/ocr/cli/jev.cpp --evaluate --store DB ID RUN MODE STATUS SOURCE "
                    "< linha.png",
    };
    argparse::flag payload{.help =
                               "Gera o JSON da imagem sem enviar ao gateway"};
    argparse::flag replay{.help =
                              "Classifica uma resposta JSON recebida em stdin"};
    argparse::flag evaluate{.help = "Envia a imagem ao JEV (chamada paga)"};
    argparse::option<std::optional<std::string>> init_db{
        .help = "Prepara o histórico JEV no banco indicado",
        .value_name = "<DB>"};
    argparse::option<std::optional<std::string>> db{
        .help = "Banco de linhas (padrão ocr.db)", .value_name = "<DB>"};
    argparse::option<std::vector<std::int64_t>> line_id{
        .help = "Lê a imagem de uma linha específica"};
    argparse::flag pending{.help =
                               "Seleciona linhas sem avaliação bem-sucedida"};
    argparse::option<std::optional<std::string>> order{
        .help = "Ordem do lote: divergence (padrão) ou id"};
    argparse::option<std::vector<std::int64_t>> limit{
        .help = "Limite total de linhas do lote"};
    argparse::flag all{.help = "Processa todas as pendências"};
    argparse::option<std::optional<int>> jobs{.help =
                                                  "Threads do lote (padrão 4)"};
    argparse::option<std::optional<int>> max_retries{
        .help =
            "Repetições por imagem após falha transitória (0 a 10, padrão 2)"};
    argparse::flag debug_response{
        .help = "Mostra a resposta HTTP completa em stderr para uma imagem"};
    argparse::flag dry_run{
        .help = "Lista IDs sem enviar imagens ou gravar resultados"};
    argparse::option<std::optional<std::string>> store{
        .help = "Grava a avaliação da imagem em stdin para o infer.py",
        .value_name = "<DB>"};
    argparse::positional<std::optional<std::int64_t>> id{
        .help = "ID reservado por infer.py"};
    argparse::positional<std::optional<std::string>> run{
        .help = "Identificador da execução"};
    argparse::positional<std::optional<std::string>> mode{.help =
                                                              "audit ou apply"};
    argparse::positional<std::optional<std::string>> status{
        .help = "Estado anterior à reserva"};
    argparse::positional<std::optional<std::string>> source{
        .help = "crop ou line_image"};

    // O SDK mantém apenas o último escalar repetido. Colete todas as
    // ocorrências para rejeitar ambiguidades antes de uma chamada paga.
    std::optional<std::int64_t> selected_id() const {
        if (line_id->empty()) {
            return std::nullopt;
        }
        return line_id->front();
    }

    std::int64_t batch_limit() const {
        if (all) {
            return std::numeric_limits<std::int64_t>::max();
        }
        return limit->empty() ? 1 : limit->front();
    }

    void validate() const {
        if (*payload + *evaluate + *replay + init_db->has_value() != 1) {
            throw std::invalid_argument(
                "Escolha --payload, --evaluate, --replay ou --init-db. "
                "Consulte --help.");
        }
        if (*max_retries &&
            (!evaluate || dry_run || **max_retries < 0 || **max_retries > 10)) {
            throw std::invalid_argument("--max-retries exige --evaluate sem "
                                        "--dry-run e valor de 0 a 10");
        }
        if (debug_response && (!evaluate || dry_run || pending || *store)) {
            throw std::invalid_argument(
                "--debug-response exige --evaluate com stdin ou --line-id");
        }
        if (line_id->size() > 1 || limit->size() > 1) {
            throw std::invalid_argument("Não repita --line-id ou --limit");
        }
        if (*order && **order != "divergence" && **order != "id") {
            throw std::invalid_argument("--order aceita divergence ou id");
        }
        const bool batch_options = !limit->empty() || all || *jobs || *order;
        const bool database =
            *db || selected_id() || pending || batch_options || dry_run;
        if (*store) {
            if (!evaluate || database || !*id || !*run || !*mode || !*status ||
                !*source) {
                throw std::invalid_argument(
                    "Use --evaluate --store DB ID RUN MODE STATUS SOURCE");
            }
            return;
        }
        if (*id || *run || *mode || *status || *source) {
            throw std::invalid_argument(
                "Argumentos posicionais exigem --store");
        }
        if (!database) {
            return;
        }
        if (pending) {
            if (!evaluate || selected_id() || (limit->empty() != *all)) {
                throw std::invalid_argument(
                    "Use --evaluate --pending (--limit N | --all) [--jobs N] "
                    "[--dry-run]");
            }
        } else if (!selected_id() || batch_options || (!evaluate && !payload) ||
                   (payload && dry_run)) {
            throw std::invalid_argument(
                "Use --payload ou --evaluate com --line-id ID. Opções de lote "
                "exigem --pending.");
        }
        if (selected_id().value_or(1) <= 0 || batch_limit() <= 0 ||
            jobs->value_or(1) <= 0) {
            throw std::invalid_argument(
                "--line-id, --limit e --jobs exigem inteiros positivos");
        }
    }
};
} // namespace pdfocr::ocr::jev
