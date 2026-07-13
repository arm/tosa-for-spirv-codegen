..
   SPDX-FileCopyrightText: Copyright 2025-2026 Arm Limited and/or its affiliates <open-source-office@arm.com>
   SPDX-License-Identifier: Apache-2.0

.. _tosaserializationparser-api-usage:

TosaSerializationParser API Usage
=================================

.. include:: ../generated/README.md
    :parser: myst_parser.sphinx_
    :start-after: ### TOSA Serialization Parser
    :end-before: ### VGF Writer

Parser API Reference
-------------------

.. doxygenfunction:: tfsc::parsers::IParser::GenerateSPIRV
   :project: TFSC

.. doxygenfunction:: tfsc::parsers::IParser::GenerateSPIRVModule
   :project: TFSC

.. doxygenfunction:: tfsc::parsers::IParser::GetExternalConstants
   :project: TFSC
