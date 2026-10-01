#pragma once

// Project-wide ETL configuration, picked up automatically by <etl/platform.h>.
// Errors are reported through etl::error_handler (see main.cpp) instead of being ignored.

#define ETL_LOG_ERRORS
#define ETL_VERBOSE_ERRORS
#define ETL_CHECK_PUSH_POP
#define ETL_CHECK_INDEX_OPERATOR
