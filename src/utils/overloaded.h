//----------------------------------------------------------------------------------------------------------------------
// Overloaded
//----------------------------------------------------------------------------------------------------------------------

#pragma once

//----------------------------------------------------------------------------------------------------------------------

// One callable made of several lambdas, for std::visit over a variant: each lambda takes one alternative, and an
// alternative no lambda takes doesn't compile, so a new outcome added to a result shows every place that reads it.
// It's a template because it takes any set of lambdas, and the deduction guide below it saves naming their types. It
// inherits from every lambda to take all their call operators as its own.
template<class... Lambdas>
// NOLINTNEXTLINE(misc-multiple-inheritance)
struct Overloaded : Lambdas...
{
    using Lambdas::operator()...;
};

template<class... Lambdas>
Overloaded(Lambdas...) -> Overloaded<Lambdas...>;

//----------------------------------------------------------------------------------------------------------------------
