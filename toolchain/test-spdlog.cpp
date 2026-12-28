/* SPDX-License-Identifier: MIT */
#include <spdlog/spdlog.h>
#include <spdlog/async_logger.h>
#include <spdlog/details/thread_pool.h>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_sinks.h>
#include <fmt/format.h>
#include <fstream>
#include <sstream>
#include <iterator>
#include <memory>
#include <cstdio>

#ifndef SPDLOG_FMT_EXTERNAL
#error Le fournisseur fmt externe compilé est requis
#endif
static_assert(FMT_VERSION==120201);
#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr,"Échec ligne %d\n",__LINE__); return 1; } } while (0)
int main(int argc,char** argv)
{
    REQUIRE(argc==2 && SPDLOG_VER_MAJOR==1 && SPDLOG_VER_MINOR==17 && SPDLOG_VER_PATCH==0);
    REQUIRE(spdlog::default_logger()!=nullptr);
    std::ostringstream memory;
    auto sink=std::make_shared<spdlog::sinks::ostream_sink_mt>(memory);
    spdlog::logger log("kit-memory",sink);
    log.set_pattern("%z|%l|%v",spdlog::pattern_time_type::utc);
    log.set_level(spdlog::level::info);
    log.info("kit {} {}",123,"caf\xC3\xA9");
    log.debug("filtré");
    log.flush();
    REQUIRE(memory.str()=="+00:00|info|kit 123 caf\xC3\xA9\n");

    std::ostringstream queue;
    auto async_sink=std::make_shared<spdlog::sinks::ostream_sink_mt>(queue);
    {
        auto pool=std::make_shared<spdlog::details::thread_pool>(32,1);
        auto async=std::make_shared<spdlog::async_logger>("kit-async",async_sink,pool,spdlog::async_overflow_policy::block);
        async->set_pattern("%v");
        for(int i=0;i<5;i++) async->info("ligne {}",i);
        async->flush();
        // La destruction du pool attend le traitement de la file locale.
        pool.reset();
        async.reset();
    }
    REQUIRE(queue.str()=="ligne 0\nligne 1\nligne 2\nligne 3\nligne 4\n");

    {
        auto file_sink=std::make_shared<spdlog::sinks::basic_file_sink_mt>(argv[1],true);
        spdlog::logger file("kit-file",file_sink);
        file.set_pattern("%l|%v");
        file.warn("fichier {}",42);
        file.flush();
    }
    std::ifstream input(argv[1],std::ios::binary);
    REQUIRE(input.good());
    std::string bytes((std::istreambuf_iterator<char>(input)),{});
    REQUIRE(bytes=="warning|fichier 42\n");

    auto console_sink=std::make_shared<spdlog::sinks::stdout_sink_mt>();
    spdlog::logger console("kit-console",console_sink);
    console.set_pattern("%v");
    console.info("spdlog : mémoire, fichier explicite, UTC et file async exacts");
    console.flush();
    return 0;
}
