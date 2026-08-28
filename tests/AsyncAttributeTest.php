<?php

declare(strict_types=1);

use JefyOkta\PhpPromise\Promise;

#[Async]
function async_attr_add(int $left, int $right): mixed
{
    return $left + $right;
}

#[Async]
function async_attr_fails(): mixed
{
    throw new RuntimeException('expected failure');
}

final class AsyncAttributeCalculator
{
    #[Async]
    public function multiply(int $left, int $right): mixed
    {
        return $left * $right;
    }

    #[Async]
    public static function subtract(int $left, int $right): mixed
    {
        return $left - $right;
    }
}

it('wraps an attributed function in a promise', function (): void {
    $promise = async_attr_add(20, 22);

    expect($promise)->toBeInstanceOf(Promise::class)
        ->and($promise->wait())->toBe(42);
});

it('wraps instance and static methods in promises', function (): void {
    $instancePromise = (new AsyncAttributeCalculator())->multiply(6, 7);
    $staticPromise = AsyncAttributeCalculator::subtract(50, 8);

    expect($instancePromise)->toBeInstanceOf(Promise::class)
        ->and($instancePromise->wait())->toBe(42)
        ->and($staticPromise)->toBeInstanceOf(Promise::class)
        ->and($staticPromise->wait())->toBe(42);
});

it('converts an exception into a rejected promise', function (): void {
    expect(fn () => async_attr_fails()->wait())
        ->toThrow(RuntimeException::class, 'expected failure');
});
