#pragma once

#define DEFER(function) [[gnu::cleanup(function)]]
