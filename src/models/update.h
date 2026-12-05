//----------------------------------------------------------------------------------------------------------------------
// Update
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <string>
#include <variant>

//----------------------------------------------------------------------------------------------------------------------

// Where an update stands. A check that finds a newer version downloads it straight away.
namespace UpdateStatus
{
// No check has run yet.
struct Idle
{
};

struct Checking
{
};

struct Downloading
{
    int percent = 0;
};

struct UpToDate
{
};

// Downloaded, and applied when padish quits.
struct Ready
{
    std::string version;
};

struct Failed
{
};
}

using UpdateStatusModel = std::variant<UpdateStatus::Idle, UpdateStatus::Checking, UpdateStatus::Downloading,
                                       UpdateStatus::UpToDate, UpdateStatus::Ready, UpdateStatus::Failed>;

//----------------------------------------------------------------------------------------------------------------------
