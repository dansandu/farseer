#include "dansandu/farseer/internal/protocol_validation.hpp"
#include "dansandu/farseer/exception.hpp"
#include "dansandu/farseer/internal/protocol_definition.hpp"
#include "dansandu/radiance/radiance.hpp"

using dansandu::farseer::ProtocolSize;
using dansandu::farseer::exception::DuplicateFieldNameError;
using dansandu::farseer::exception::DuplicateProtocolNameError;
using dansandu::farseer::exception::InvalidProtocolNamespaceError;
using dansandu::farseer::exception::MessageNameNotDefinedError;
using dansandu::farseer::exception::ProtocolFieldSelfReferenceError;
using dansandu::farseer::internal::protocol_definition::FieldDefinition;
using dansandu::farseer::internal::protocol_definition::MessageProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::ProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::RequestProtocolDefinition;
using dansandu::farseer::internal::protocol_definition::Type;
using dansandu::farseer::internal::protocol_definition::TypeDefinition;
using dansandu::farseer::internal::protocol_validation::validateProtocolDefinition;
using dansandu::farseer::internal::protocol_validation::validateProtocolNamespace;

TEST_CLASS(ProtocolValidationTest)
{
public:
    TEST_METHOD(message_undefined_message_type)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages =
                {
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "Person",
                        .fields =
                            {
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromMessage("House", true, ProtocolSize{32}),
                                    .name = "residence",
                                },
                            },
                    },
                },
            .requests = {},
        };

        REQUIRE_THROW(MessageNameNotDefinedError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(message_defined_after_usage)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages =
                {
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "Person",
                        .fields =
                            {
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromMessage("House", true, ProtocolSize{32}),
                                    .name = "residence",
                                },
                            },
                    },
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "House",
                        .fields = {},
                    },
                },
            .requests = {},
        };

        REQUIRE_THROW(MessageNameNotDefinedError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(duplicate_message_name)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages =
                {
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "Person",
                        .fields =
                            {
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                    .name = "name",
                                },
                            },
                    },
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "Person",
                        .fields =
                            {
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                    .name = "fullName",
                                },
                            },
                    },
                },
            .requests = {},
        };

        REQUIRE_THROW(DuplicateProtocolNameError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(message_field_self_reference)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages =
                {
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "Person",
                        .fields =
                            {
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                    .name = "name",
                                },
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromMessage("Person", false, ProtocolSize{64}),
                                    .name = "parent",
                                },
                            },
                    },
                },
            .requests = {},
        };

        REQUIRE_THROW(ProtocolFieldSelfReferenceError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(message_duplicate_field_name)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages =
                {
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "Product",
                        .fields =
                            {
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                    .name = "id",
                                },
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromSimple(Type::u32),
                                    .name = "age",
                                },
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromSimple(Type::i64),
                                    .name = "id",
                                },
                            },
                    },
                },
            .requests = {},
        };

        REQUIRE_THROW(DuplicateFieldNameError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(request_undefined_message_type)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages = {},
            .requests = {
                RequestProtocolDefinition{
                    .fileNamespace = "organization.artifact.module",
                    .name = "Person",
                    .requestFields =
                        {
                            FieldDefinition{
                                .typeDefinition = TypeDefinition::fromMessage("House", false, ProtocolSize{64}),
                                .name = "residence",
                            },
                        },
                    .responseFields = {},
                },
            },
        };

        REQUIRE_THROW(MessageNameNotDefinedError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(request_duplicate_message_name)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages =
                {
                    MessageProtocolDefinition{
                        .fileNamespace = "organization.artifact.module",
                        .name = "Person",
                        .fields =
                            {
                                FieldDefinition{
                                    .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                    .name = "name",
                                },
                            },
                    },
                },
            .requests = {
                RequestProtocolDefinition{
                    .fileNamespace = "organization.artifact.module",
                    .name = "Person",
                    .requestFields =
                        {
                            FieldDefinition{
                                .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                .name = "fullName",
                            },
                        },
                    .responseFields = {},
                },
            },
        };

        REQUIRE_THROW(DuplicateProtocolNameError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(request_field_self_reference)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages = {},
            .requests = {
                RequestProtocolDefinition{
                    .fileNamespace = "organization.artifact.module",
                    .name = "Person",
                    .requestFields =
                        {
                            FieldDefinition{
                                .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                .name = "name",
                            },
                            FieldDefinition{
                                .typeDefinition = TypeDefinition::fromMessage("Person", false, ProtocolSize{64}),
                                .name = "parent",
                            },
                        },
                    .responseFields = {},
                },
            },
        };

        REQUIRE_THROW(ProtocolFieldSelfReferenceError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(duplicate_request_field_name)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages = {},
            .requests = {
                RequestProtocolDefinition{
                    .fileNamespace = "organization.artifact.module",
                    .name = "Product",
                    .requestFields =
                        {
                            FieldDefinition{
                                .typeDefinition = TypeDefinition::fromSimple(Type::string),
                                .name = "id",
                            },
                            FieldDefinition{
                                .typeDefinition = TypeDefinition::fromSimple(Type::u32),
                                .name = "age",
                            },
                            FieldDefinition{
                                .typeDefinition = TypeDefinition::fromSimple(Type::i64),
                                .name = "id",
                            },
                        },
                    .responseFields = {},
                },
            },
        };

        REQUIRE_THROW(DuplicateFieldNameError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(duplicate_response_field_name)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages = {},
            .requests = {
                RequestProtocolDefinition{
                    .fileNamespace = "organization.artifact.module",
                    .name = "Product",
                    .requestFields = {},
                    .responseFields = {
                        FieldDefinition{
                            .typeDefinition = TypeDefinition::fromSimple(Type::string),
                            .name = "id",
                        },
                        FieldDefinition{
                            .typeDefinition = TypeDefinition::fromSimple(Type::u32),
                            .name = "age",
                        },
                        FieldDefinition{
                            .typeDefinition = TypeDefinition::fromSimple(Type::i64),
                            .name = "id",
                        },
                    },
                },
            },
        };

        REQUIRE_THROW(DuplicateFieldNameError, validateProtocolDefinition(protocolDefinition));
    }

    TEST_METHOD(namespace_inside_organization_and_artifact)
    {
        const auto protocolDefinition = ProtocolDefinition{
            .fileNamespace = "organization.artifact.module",
            .messages = {},
            .requests = {},
        };

        validateProtocolNamespace(protocolDefinition, "organization", "artifact");
    }

    TEST_METHOD(namespace_outside_organization_and_artifact)
    {
        for (const auto fileNamespace :
             {"other.artifact.module", "organization.other.module", "organization.artifact2.module",
              "organization.artifact", "module"})
        {
            const auto protocolDefinition = ProtocolDefinition{
                .fileNamespace = fileNamespace,
                .messages = {},
                .requests = {},
            };

            REQUIRE_THROW(
                InvalidProtocolNamespaceError, validateProtocolNamespace(protocolDefinition, "organization", "artifact")
            );
        }
    }
};
