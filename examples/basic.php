<?php

declare(strict_types=1);

require dirname(__DIR__) . '/vendor/autoload.php';

#[Async]
function fetchUser(int $id): mixed
{
    return ['id' => $id, 'name' => 'Jefy'];
}

final class UserService
{
    #[Async]
    public function find(int $id): mixed
    {
        return fetchUser($id);
    }
}

$promise = (new UserService())->find(42);

$fn = #[Async] function () {

    return "closure";
};

assert($fn() instanceof JefyOkta\PhpPromise\Promise);

assert($promise instanceof JefyOkta\PhpPromise\Promise);
$promise->then(static fn(array $user) => var_dump($user));
