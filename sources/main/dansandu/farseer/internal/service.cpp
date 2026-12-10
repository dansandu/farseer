#include "dansandu/ballotin/file_system.hpp"
#include "dansandu/farseer/internal/cpp_protocol.hpp"
#include "dansandu/farseer/internal/protocol_definition_parsing.hpp"
#include "dansandu/farseer/internal/protocol_validation.hpp"
#include "dansandu/service_runner/service_registry.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

using dansandu::ballotin::file_system::readAsciiFile;
using dansandu::ballotin::file_system::writeAsciiFile;
using dansandu::farseer::internal::cpp_protocol::generateProtocolCppHeader;
using dansandu::farseer::internal::cpp_protocol::generateProtocolCppSource;
using dansandu::farseer::internal::protocol_definition_parsing::parseProtocolDefinition;
using dansandu::farseer::internal::protocol_validation::validateProtocolNamespace;

namespace dansandu::farseer::internal::service
{

namespace
{

struct ProgramArgumentValues
{
    std::string protocolFilePath;
    std::string cppHeaderFilePath;
    std::string cppSourceFilePath;
    std::string organization;
    std::string artifact;
};

struct ProgramArgument
{
    std::string flag;
    std::string description;
    std::string error;
    std::string ProgramArgumentValues::* value;
};

// The service runner supplies its executable path, the service library path and the service name before the service
// arguments.
constexpr auto firstServiceArgumentIndex = 3;

int generateProtocolSourceFiles(const int argumentsCount, const char* const* const arguments)
{
    const auto programArguments = std::vector<ProgramArgument>{
        ProgramArgument{
            .flag = "--protocol",
            .description = "path to the protocol definition file",
            .error = "The protocol definition file path was not provided.",
            .value = &ProgramArgumentValues::protocolFilePath,
        },
        ProgramArgument{
            .flag = "--cpp-header",
            .description = "file path for the generated C++ header",
            .error = "The C++ header file path was not provided.",
            .value = &ProgramArgumentValues::cppHeaderFilePath,
        },
        ProgramArgument{
            .flag = "--cpp-source",
            .description = "file path for the generated C++ source",
            .error = "The C++ source file path was not provided.",
            .value = &ProgramArgumentValues::cppSourceFilePath,
        },
        ProgramArgument{
            .flag = "--organization",
            .description = "the organization of the generated protocol",
            .error = "The organization was not provided.",
            .value = &ProgramArgumentValues::organization,
        },
        ProgramArgument{
            .flag = "--artifact",
            .description = "the artifact of the generated protocol",
            .error = "The artifact was not provided.",
            .value = &ProgramArgumentValues::artifact,
        },
    };

    if (argumentsCount <= firstServiceArgumentIndex)
    {
        std::cout << "Generate C++ source from a given protocol definition file." << std::endl << std::endl;

        for (const auto& programArgument : programArguments)
        {
            std::cout << "    " << programArgument.flag << std::endl
                      << "        " << programArgument.description << std::endl;
        }

        return 0;
    }

    auto values = ProgramArgumentValues{};

    auto index = firstServiceArgumentIndex;

    while (index < argumentsCount)
    {
        const auto position = std::ranges::find_if(
            programArguments, [&](const auto& programArgument) { return programArgument.flag == arguments[index]; }
        );

        if (position == programArguments.end())
        {
            std::cerr << "Invalid argument '" << arguments[index] << "'" << std::endl;
            return 5;
        }

        if (index + 1 == argumentsCount)
        {
            std::cerr << position->error << std::endl;
            return 6;
        }

        values.*(position->value) = arguments[index + 1];

        index += 2;
    }

    for (const auto& programArgument : programArguments)
    {
        if ((values.*(programArgument.value)).empty())
        {
            std::cerr << programArgument.error << std::endl;
            return 7;
        }
    }

    const auto protocolFile = readAsciiFile(values.protocolFilePath);
    const auto protocol = parseProtocolDefinition(protocolFile);

    validateProtocolNamespace(protocol, values.organization, values.artifact);

    const auto cppHeader = generateProtocolCppHeader(protocol, values.organization, values.artifact);
    const auto cppSource = generateProtocolCppSource(protocol);

    writeAsciiFile(values.cppHeaderFilePath, cppHeader);
    writeAsciiFile(values.cppSourceFilePath, cppSource);

    return 0;
}

}

DANSANDU_SERVICE_RUNNER_REGISTER_SERVICE("dansandu-farseer-generate_protocol", generateProtocolSourceFiles);

}
