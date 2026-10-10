#include <tm_kit/infra/Environments.hpp>
#include <tm_kit/infra/TopDownSinglePassIterationApp.hpp>
#include <tm_kit/infra/WithTimeData.hpp>
#include <tm_kit/basic/ByteData.hpp>
#include <tm_kit/basic/IntIDComponent.hpp>
#include <tm_kit/basic/SerializationHelperMacros.hpp>
#include <tm_kit/basic/GenericIOStreamImporterExporter.hpp>
#include <tm_kit/basic/single_pass_iteration_clock/ClockComponent.hpp>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace dev::cd606::tm;
using namespace dev::cd606::tm::basic;
using namespace dev::cd606::tm::infra;

struct TrivialLoggingComponent {
    static inline void log(LogLevel, std::string const &) {}
};

using TestEnv = Environment<
    basic::IntIDComponent<uint8_t>
    , CheckTimeComponent<false>
    , FlagExitControlComponent
    , TrivialLoggingComponent
    , basic::single_pass_iteration_clock::ClockComponent<
        std::chrono::system_clock::time_point
    >
>;

using M = TopDownSinglePassIterationApp<TestEnv>;
using R = AppRunner<M>;
using GIOS = GenericIOStreamImporterExporter<M>;

//Test data structure, following the TestType style of SerializationTest.cpp:
//a tuple mixing an enum, floating point, variable-length string, container and
//nested-tuple fields. Field 0 doubles as the time source for TimeExtractor.
TM_BASIC_CBOR_CAPABLE_ENUM_AS_STRING_WITH_ALTERNATES(TestEnum, ((Item1, "first item")) ((Item2, "second item")) ((Item3, "third item")));
TM_BASIC_CBOR_CAPABLE_ENUM_AS_STRING_WITH_ALTERNATES_SERIALIZE(TestEnum, ((Item1, "first item")) ((Item2, "second item")) ((Item3, "third item")));

using TestType = std::tuple<
    int64_t                                 //field 0: epoch millis, drives TimeExtractor
    , TestEnum
    , double
    , std::string                           //variable-length payload, controls record size
    , std::vector<uint16_t>
    , std::map<std::string, int32_t>
    , char
    , std::tuple<float, double>
>;

static constexpr int64_t BASE_EPOCH_MS = 1700000000000LL;

//Derives the time point from field 0, so that SimpleDeserializingReader (which
//extracts time from the value) and SimpleDeserializingReaderWithTime (which reads
//an explicitly written time) both yield the same time point for a given record.
struct TestTimeExtractor {
    std::chrono::system_clock::time_point operator()(TestType const &t) const {
        return std::chrono::system_clock::time_point {
            std::chrono::milliseconds(std::get<0>(t))
        };
    }
};

inline std::chrono::system_clock::time_point timeForSeq(std::size_t seq) {
    return std::chrono::system_clock::time_point {
        std::chrono::milliseconds(BASE_EPOCH_MS+static_cast<int64_t>(seq))
    };
}

inline TestType buildRecord(std::size_t seq, std::size_t payloadSize) {
    static TestEnum const enums[3] = {TestEnum::Item1, TestEnum::Item2, TestEnum::Item3};
    std::string payload;
    payload.resize(payloadSize);
    for (std::size_t ii = 0; ii < payloadSize; ++ii) {
        payload[ii] = static_cast<char>('a'+((seq*7+ii*13)%26));
    }
    return TestType {
        BASE_EPOCH_MS+static_cast<int64_t>(seq)
        , enums[seq%3]
        , 1.5*static_cast<double>(seq)+0.25
        , std::move(payload)
        , std::vector<uint16_t> {static_cast<uint16_t>(seq%65536), 1000, 2000}
        , std::map<std::string, int32_t> {{"a", static_cast<int32_t>(seq)}, {"b", -1}}
        , static_cast<char>('A'+(seq%26))
        , std::tuple<float, double> {static_cast<float>(seq)+0.5f, static_cast<double>(seq)*2.0}
    };
}

//Temporary file under /tmp, removed by the destructor.
class TempFile {
private:
    std::string path_;
public:
    explicit TempFile(std::string const &tag) {
        static int counter = 0;
        std::ostringstream oss;
        oss << "/tmp/tm_kit_gios_test_" << tag << '_' << (++counter) << ".dat";
        path_ = oss.str();
        std::remove(path_.c_str());
    }
    ~TempFile() {
        std::remove(path_.c_str());
    }
    TempFile(TempFile const &) = delete;
    TempFile &operator=(TempFile const &) = delete;
    std::string const &path() const {
        return path_;
    }
    std::size_t size() const {
        std::ifstream is(path_, std::ios::binary|std::ios::ate);
        if (!is) {
            return 0;
        }
        return static_cast<std::size_t>(is.tellg());
    }
};

static int g_failures = 0;

inline void check(bool ok, std::string const &what) {
    if (!ok) {
        std::cout << "    FAIL: " << what << "\n";
        ++g_failures;
    }
}

//Compares two records by their CBOR encodings; avoids relying on operator== for
//every nested field type.
inline bool sameRecord(TestType const &a, TestType const &b) {
    return bytedata_utils::RunCBORSerializer<TestType>::apply(a)
        == bytedata_utils::RunCBORSerializer<TestType>::apply(b);
}

using TP = std::chrono::system_clock::time_point;
using WT = WithTime<TestType, TP>;

using PlainWriter = SimpleSerializingWriter<TestType>;
using PlainReader = SimpleDeserializingReader<TestType, TestTimeExtractor>;
using TimedWriter = SimpleSerializingWriterWithTime<
    TestType, SystemTimePointWriter<std::chrono::milliseconds>
>;
using TimedReader = SimpleDeserializingReaderWithTime<
    TestType, SystemTimePointReader<std::chrono::milliseconds>
>;

//Direct writer/reader round trip: exercises record framing and the readers
//without going through a data-flow graph.
template <class Writer, class Reader>
void runDirectRoundTrip(TestEnv *env, std::string const &label, std::size_t count, std::size_t payloadSize) {
    TempFile f("direct");
    {
        std::ofstream os(f.path(), std::ios::binary);
        Writer w {};
        w.start(env, os);
        for (std::size_t ii = 0; ii < count; ++ii) {
            w.writeOne(env, os, WT {timeForSeq(ii), buildRecord(ii, payloadSize), (ii+1 == count)});
        }
        os.flush();
    }
    std::ifstream is(f.path(), std::ios::binary);
    Reader r {};
    r.start(env, is);
    for (std::size_t ii = 0; ii < count; ++ii) {
        auto d = r.readOne(env, is);
        if (!d) {
            check(false, label+": stream ended early at record "+std::to_string(ii));
            return;
        }
        if (std::get<0>(*d) != timeForSeq(ii)) {
            check(false, label+": wrong time point at record "+std::to_string(ii));
            return;
        }
        if (!sameRecord(std::get<1>(*d), buildRecord(ii, payloadSize))) {
            check(false, label+": payload mismatch at record "+std::to_string(ii));
            return;
        }
    }
    check(!r.readOne(env, is), label+": unexpected trailing data");
    std::cout << "    " << label << ": " << count << " records, payload "
        << payloadSize << "B, file " << f.size() << "B\n";
}

//Importer generating `count` records of the given payload size, last one final.
inline std::shared_ptr<M::Importer<TestType>> makeRecordImporter(std::size_t count, std::size_t payloadSize) {
    return M::simpleImporter<TestType>(
        [count, payloadSize, seq=(std::size_t) 0](M::StateType *e) mutable -> std::tuple<bool, M::Data<TestType>> {
            if (seq >= count) {
                return {false, std::nullopt};
            }
            std::size_t ii = seq++;
            return {(seq < count), {M::InnerData<TestType> {
                e
                , {
                    timeForSeq(ii)
                    , buildRecord(ii, payloadSize)
                    , (seq >= count)
                }
            }}};
        }
    );
}

//Round trip through the data-flow graph, using the importer/exporter nodes that
//GenericIOStreamImporterExporter itself provides.
void runGraphRoundTrip(std::string const &label, std::size_t count, std::size_t payloadSize, bool flushImmediately) {
    TempFile f("graph");
    {
        TestEnv env;
        R r(&env);
        std::ofstream os(f.path(), std::ios::binary);
        r.exportItem(
            "writer"
            , GIOS::createExporter<TestType, TimedWriter>(os, TimedWriter {}, false, flushImmediately)
            , r.importItem("source", makeRecordImporter(count, payloadSize))
        );
        r.finalize();
    }
    std::vector<TestType> collected;
    std::vector<TP> times;
    {
        TestEnv env;
        R r(&env);
        std::shared_ptr<std::istream> is = std::make_shared<std::ifstream>(f.path(), std::ios::binary);
        r.exportItem(
            "sink"
            , M::simpleExporter<TestType>([&collected, &times](M::InnerData<TestType> &&d) {
                times.push_back(d.timedData.timePoint);
                collected.push_back(std::move(d.timedData.value));
            })
            , r.importItem("reader", GIOS::createImporter<TestType, TimedReader>(is, TimedReader {}))
        );
        r.finalize();
    }
    if (collected.size() != count) {
        check(false, label+": expected "+std::to_string(count)+" records, got "+std::to_string(collected.size()));
        return;
    }
    for (std::size_t ii = 0; ii < count; ++ii) {
        if (times[ii] != timeForSeq(ii)) {
            check(false, label+": wrong time point at record "+std::to_string(ii));
            return;
        }
        if (!sameRecord(collected[ii], buildRecord(ii, payloadSize))) {
            check(false, label+": payload mismatch at record "+std::to_string(ii));
            return;
        }
    }
    std::cout << "    " << label << " (flushImmediately=" << (flushImmediately?"true":"false")
        << "): " << count << " records, file " << f.size() << "B\n";
}

//Multi-stream merge: two files each holding half of the sequence, merged back
//into ascending time order by the priority-queue based importer.
void runMergeTest(std::size_t count, std::size_t payloadSize) {
    TempFile fa("merge_a"), fb("merge_b");
    {
        TestEnv env;
        std::ofstream oa(fa.path(), std::ios::binary), ob(fb.path(), std::ios::binary);
        TimedWriter wa {}, wb {};
        wa.start(&env, oa);
        wb.start(&env, ob);
        for (std::size_t ii = 0; ii < count; ++ii) {
            WT item {timeForSeq(ii), buildRecord(ii, payloadSize), false};
            if (ii%2 == 0) {
                wa.writeOne(&env, oa, std::move(item));
            } else {
                wb.writeOne(&env, ob, std::move(item));
            }
        }
        oa.flush();
        ob.flush();
    }
    std::vector<TP> times;
    std::vector<TestType> collected;
    std::size_t finalCount = 0;
    {
        TestEnv env;
        R r(&env);
        GenericIStreamImporterSpec<M> spec;
        spec.push_back(OneGenericIStreamImporterSpec<M> {
            std::make_shared<std::ifstream>(fa.path(), std::ios::binary), nullptr
        });
        spec.push_back(OneGenericIStreamImporterSpec<M> {
            std::make_shared<std::ifstream>(fb.path(), std::ios::binary), nullptr
        });
        r.exportItem(
            "sink"
            , M::simpleExporter<TestType>([&times, &collected, &finalCount](M::InnerData<TestType> &&d) {
                times.push_back(d.timedData.timePoint);
                if (d.timedData.finalFlag) {
                    ++finalCount;
                }
                collected.push_back(std::move(d.timedData.value));
            })
            , r.importItem("merged", GIOS::createImporter<TestType, TimedReader>(spec, TimedReader {}))
        );
        r.finalize();
    }
    if (collected.size() != count) {
        check(false, "merge: expected "+std::to_string(count)+" records, got "+std::to_string(collected.size()));
        return;
    }
    for (std::size_t ii = 0; ii < count; ++ii) {
        if (times[ii] != timeForSeq(ii)) {
            check(false, "merge: out of order at position "+std::to_string(ii));
            return;
        }
        if (!sameRecord(collected[ii], buildRecord(ii, payloadSize))) {
            check(false, "merge: payload mismatch at position "+std::to_string(ii));
            return;
        }
    }
    check(finalCount == 1, "merge: expected exactly one final flag, got "+std::to_string(finalCount));
    std::cout << "    merge of 2 streams: " << count << " records in ascending time order\n";
}

inline std::string readWholeFile(std::string const &path) {
    std::ifstream is(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(is), std::istreambuf_iterator<char>());
}

//flushImmediately only controls when bytes leave the ostream, never what bytes
//are produced, so both settings must yield identical files.
void runFlushParityTest(std::size_t count, std::size_t payloadSize) {
    TempFile fa("flush_on"), fb("flush_off");
    for (int pass = 0; pass < 2; ++pass) {
        TestEnv env;
        R r(&env);
        std::ofstream os((pass == 0)?fa.path():fb.path(), std::ios::binary);
        r.exportItem(
            "writer"
            , GIOS::createExporter<TestType, TimedWriter>(os, TimedWriter {}, false, (pass == 0))
            , r.importItem("source", makeRecordImporter(count, payloadSize))
        );
        r.finalize();
    }
    auto a = readWholeFile(fa.path());
    auto b = readWholeFile(fb.path());
    check(!a.empty(), "flush parity: no output produced");
    check(a == b, "flush parity: flushImmediately changed the bytes written");
    std::cout << "    flush parity: " << a.length() << "B identical for both settings\n";
}

struct BenchResult {
    std::size_t payloadSize;
    std::size_t count;
    std::size_t fileSize;
    double writeSeconds;
    double readSeconds;
};

//Times write and read separately. Records are built up front so that record
//construction and CBOR-independent setup do not pollute the measurement.
template <class Writer, class Reader>
BenchResult runBench(TestEnv *env, std::size_t count, std::size_t payloadSize) {
    std::vector<TestType> records;
    records.reserve(count);
    for (std::size_t ii = 0; ii < count; ++ii) {
        records.push_back(buildRecord(ii, payloadSize));
    }
    TempFile f("bench");
    BenchResult res {payloadSize, count, 0, 0.0, 0.0};

    auto t0 = std::chrono::steady_clock::now();
    {
        std::ofstream os(f.path(), std::ios::binary);
        Writer w {};
        w.start(env, os);
        for (std::size_t ii = 0; ii < count; ++ii) {
            w.writeOne(env, os, WT {timeForSeq(ii), std::move(records[ii]), (ii+1 == count)});
        }
        os.flush();
    }
    auto t1 = std::chrono::steady_clock::now();
    res.fileSize = f.size();

    std::size_t readCount = 0;
    {
        std::ifstream is(f.path(), std::ios::binary);
        Reader rd {};
        rd.start(env, is);
        while (auto d = rd.readOne(env, is)) {
            ++readCount;
        }
    }
    auto t2 = std::chrono::steady_clock::now();

    check(readCount == count, "bench payload "+std::to_string(payloadSize)+": read back "
        +std::to_string(readCount)+" of "+std::to_string(count));
    res.writeSeconds = std::chrono::duration<double>(t1-t0).count();
    res.readSeconds = std::chrono::duration<double>(t2-t1).count();
    return res;
}

inline double safeDiv(double a, double b) {
    return (b > 0.0)?(a/b):0.0;
}

inline void printBenchHeader(std::string const &title) {
    std::cout << "  " << title << "\n    "
        << std::setw(10) << "payload"
        << std::setw(9) << "records"
        << std::setw(10) << "file(MB)"
        << std::setw(11) << "write(ms)"
        << std::setw(10) << "read(ms)"
        << std::setw(10) << "w MB/s"
        << std::setw(10) << "r MB/s"
        << std::setw(12) << "w rec/s"
        << std::setw(12) << "r rec/s"
        << "\n";
}

inline void printBenchRow(BenchResult const &r) {
    double mb = static_cast<double>(r.fileSize)/(1024.0*1024.0);
    std::cout << "    " << std::fixed
        << std::setw(10) << r.payloadSize
        << std::setw(9) << r.count
        << std::setw(10) << std::setprecision(2) << mb
        << std::setw(11) << std::setprecision(2) << (r.writeSeconds*1000.0)
        << std::setw(10) << std::setprecision(2) << (r.readSeconds*1000.0)
        << std::setw(10) << std::setprecision(1) << safeDiv(mb, r.writeSeconds)
        << std::setw(10) << std::setprecision(1) << safeDiv(mb, r.readSeconds)
        << std::setw(12) << std::setprecision(0) << safeDiv(static_cast<double>(r.count), r.writeSeconds)
        << std::setw(12) << std::setprecision(0) << safeDiv(static_cast<double>(r.count), r.readSeconds)
        << "\n";
}

//An empty stream must report end-of-data rather than a spurious record.
template <class Reader>
void runEmptyStreamTest(TestEnv *env, std::string const &label) {
    TempFile f("empty");
    {
        std::ofstream os(f.path(), std::ios::binary);
    }
    std::ifstream is(f.path(), std::ios::binary);
    Reader r {};
    r.start(env, is);
    check(!r.readOne(env, is), label+": empty stream yielded a record");
}

//A stream cut in the middle of the last record must return the intact prefix and
//then stop, instead of returning garbage or looping.
template <class Writer, class Reader>
void runTruncatedStreamTest(TestEnv *env, std::string const &label, std::size_t count, std::size_t payloadSize) {
    TempFile f("trunc");
    {
        std::ofstream os(f.path(), std::ios::binary);
        Writer w {};
        w.start(env, os);
        for (std::size_t ii = 0; ii < count; ++ii) {
            w.writeOne(env, os, WT {timeForSeq(ii), buildRecord(ii, payloadSize), (ii+1 == count)});
        }
        os.flush();
    }
    std::size_t full = f.size();
    std::string bytes = readWholeFile(f.path());
    //drop enough of the tail to damage the final record but not the ones before it
    std::size_t keep = full-(full/count)/2;
    {
        std::ofstream os(f.path(), std::ios::binary|std::ios::trunc);
        os.write(bytes.data(), static_cast<std::streamsize>(keep));
        os.flush();
    }
    std::ifstream is(f.path(), std::ios::binary);
    Reader r {};
    r.start(env, is);
    std::size_t got = 0;
    while (auto d = r.readOne(env, is)) {
        if (!sameRecord(std::get<1>(*d), buildRecord(got, payloadSize))) {
            check(false, label+": truncated stream corrupted record "+std::to_string(got));
            return;
        }
        ++got;
    }
    check(got == count-1, label+": truncated stream returned "+std::to_string(got)
        +" records, expected "+std::to_string(count-1));
}

int main() {
    TestEnv env;

    std::cout << "=== correctness ===\n";
    std::cout << "  direct round trip, time extracted from the value:\n";
    runDirectRoundTrip<PlainWriter, PlainReader>(&env, "plain 64B", 100, 64);
    runDirectRoundTrip<PlainWriter, PlainReader>(&env, "plain 4KB", 50, 4096);
    std::cout << "  direct round trip, time written into the record:\n";
    runDirectRoundTrip<TimedWriter, TimedReader>(&env, "timed 64B", 100, 64);
    runDirectRoundTrip<TimedWriter, TimedReader>(&env, "timed 4KB", 50, 4096);

    std::cout << "  records larger than the removed BufferedReader's 4MB buffer:\n";
    runDirectRoundTrip<PlainWriter, PlainReader>(&env, "plain 6MB", 3, 6*1024*1024);
    runDirectRoundTrip<TimedWriter, TimedReader>(&env, "timed 6MB", 3, 6*1024*1024);

    std::cout << "  edge cases:\n";
    runEmptyStreamTest<PlainReader>(&env, "plain");
    runEmptyStreamTest<TimedReader>(&env, "timed");
    runTruncatedStreamTest<PlainWriter, PlainReader>(&env, "plain", 20, 1024);
    runTruncatedStreamTest<TimedWriter, TimedReader>(&env, "timed", 20, 1024);
    std::cout << "    empty and mid-record-truncated streams handled\n";

    std::cout << "  through the data-flow graph:\n";
    runGraphRoundTrip("graph", 200, 512, true);
    runGraphRoundTrip("graph", 200, 512, false);
    runFlushParityTest(200, 512);
    runMergeTest(200, 512);

    std::cout << "\n=== efficiency ===\n";
    struct Config {
        std::size_t count;
        std::size_t payloadSize;
    };
    static Config const configs[] = {
        {20000, 64}
        , {20000, 1024}
        , {4000, 16*1024}
        , {200, 256*1024}
        , {16, 4*1024*1024}
    };

    printBenchHeader("time extracted from the value (SimpleSerializingWriter/Reader):");
    for (auto const &c : configs) {
        printBenchRow(runBench<PlainWriter, PlainReader>(&env, c.count, c.payloadSize));
    }
    printBenchHeader("time written into the record (…WithTime variants):");
    for (auto const &c : configs) {
        printBenchRow(runBench<TimedWriter, TimedReader>(&env, c.count, c.payloadSize));
    }

    std::cout << "\n=== result ===\n";
    if (g_failures == 0) {
        std::cout << "  all checks passed\n";
        return 0;
    }
    std::cout << "  " << g_failures << " check(s) failed\n";
    return 1;
}
