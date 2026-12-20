#include "test_singbox_config_builder.h"

#include <QtTest>

using namespace coredeck;

SingBoxConfigBuilder verifiedSingBoxLxBuilder();

SingBoxConfigBuilder verifiedSingBoxLxBuilder()
{
    return SingBoxConfigBuilder([] {
        SingBoxRuntimeInfo runtime;
        runtime.valid = true;
        runtime.singBoxLx = true;
        runtime.version = QStringLiteral("1.14.9-lx.56");
        runtime.buildTags = {QStringLiteral("with_gvisor"),QStringLiteral("with_quic"),
            QStringLiteral("with_wireguard"),QStringLiteral("with_utls"),QStringLiteral("with_xhttp"),
            QStringLiteral("with_awg"),QStringLiteral("with_trusttunnel"),QStringLiteral("with_clash_api")};
        return runtime;
    });
}

QTEST_GUILESS_MAIN(SingBoxConfigBuilderTests)

